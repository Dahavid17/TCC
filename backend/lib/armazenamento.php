<?php
declare(strict_types=1);

// Conversão das leituras dos silos/bags/reservatórios.
// O ESP32 envia a DISTÂNCIA (cm) medida pelo sensor ultrassônico no topo até a superfície do
// produto e/ou o PESO (kg) da célula de carga. Com a altura útil e a capacidade cadastradas:
//   nivel % = (altura_util - distancia) / altura_util * 100
//   volume  = capacidade * nivel %
// Se só vier o peso e a capacidade estiver em toneladas, o nível sai do peso.

// Silo criado junto com a placa (Conectar ESP32). Mesmos valores do firmware da maquete
// (iot/maquete/maquete_esp32): CODIGO_SILO = "SILO-01", sensor a 25 cm do fundo (vazio) e
// 4 cm do topo dos grãos (cheio). A placa envia a distância já descontando os 4 cm, então a
// altura útil é 25 - 4 = 21 cm.
const SILO_PADRAO = [
    'codigo'     => 'SILO-01',
    'nome'       => 'Silo de grãos',
    'produto'    => 'Milho',
    'capacidade' => 500,          // toneladas do silo real que a maquete representa
    'unidade'    => 'tonelada',
    'altura_cm'  => 21,
];

// Cria as tabelas do módulo de silos se ainda não existirem (mesmo SQL da migração 012).
function garantir_tabelas_armazenamento(PDO $pdo): void
{
    static $pronto = false;
    if ($pronto) {
        return;
    }

    $pdo->exec(
        "CREATE TABLE IF NOT EXISTS `armazenamentos` (
          `id` bigint(20) NOT NULL AUTO_INCREMENT,
          `fazenda_id` bigint(20) NOT NULL,
          `codigo` varchar(40) COLLATE utf8_unicode_ci NOT NULL,
          `nome` varchar(100) COLLATE utf8_unicode_ci NOT NULL,
          `tipo` enum('silo','bag','reservatorio','graneleiro') COLLATE utf8_unicode_ci NOT NULL DEFAULT 'silo',
          `produto` varchar(60) COLLATE utf8_unicode_ci DEFAULT NULL,
          `capacidade` decimal(14,2) NOT NULL,
          `unidade_capacidade` enum('tonelada','m3','litro','saca') COLLATE utf8_unicode_ci NOT NULL DEFAULT 'tonelada',
          `altura_util_cm` decimal(8,1) DEFAULT NULL,
          `dispositivo_codigo` varchar(40) COLLATE utf8_unicode_ci DEFAULT NULL,
          `alerta_minimo_pct` decimal(5,2) NOT NULL DEFAULT '15.00',
          `alerta_maximo_pct` decimal(5,2) NOT NULL DEFAULT '95.00',
          `data_criacao` datetime DEFAULT CURRENT_TIMESTAMP,
          PRIMARY KEY (`id`),
          KEY `idx_armazenamentos_fazenda` (`fazenda_id`),
          KEY `idx_armazenamentos_dispositivo` (`dispositivo_codigo`),
          CONSTRAINT `fk_armazenamentos_fazenda` FOREIGN KEY (`fazenda_id`) REFERENCES `fazendas` (`id`) ON DELETE CASCADE
        ) ENGINE=InnoDB DEFAULT CHARSET=utf8 COLLATE=utf8_unicode_ci"
    );

    $pdo->exec(
        "CREATE TABLE IF NOT EXISTS `leituras_armazenamento` (
          `id` bigint(20) NOT NULL AUTO_INCREMENT,
          `armazenamento_id` bigint(20) NOT NULL,
          `distancia_cm` decimal(10,2) DEFAULT NULL,
          `nivel_pct` decimal(5,2) DEFAULT NULL,
          `volume` decimal(14,2) DEFAULT NULL,
          `peso_kg` decimal(14,2) DEFAULT NULL,
          `temperatura` decimal(5,2) DEFAULT NULL,
          `umidade_graos` decimal(5,2) DEFAULT NULL,
          `origem` enum('esp32','manual','simulacao') COLLATE utf8_unicode_ci NOT NULL DEFAULT 'manual',
          `data_hora` datetime DEFAULT CURRENT_TIMESTAMP,
          PRIMARY KEY (`id`),
          KEY `idx_leituras_armazenamento_data` (`armazenamento_id`, `data_hora`),
          CONSTRAINT `fk_leituras_armazenamento` FOREIGN KEY (`armazenamento_id`) REFERENCES `armazenamentos` (`id`) ON DELETE CASCADE
        ) ENGINE=InnoDB DEFAULT CHARSET=utf8 COLLATE=utf8_unicode_ci"
    );

    $pronto = true;
}

// Garante que a placa tenha um silo ligado a ela. Se já tiver, só devolve o código.
// Senão cria um com SILO_PADRAO, usando SILO-02, SILO-03... se o produtor já usar SILO-01.
// O produtor ajusta capacidade, produto e altura depois, em Gestão Rural > Silos (IoT).
// Chamar FORA de transação (garantir_tabelas_armazenamento pode criar tabela).
function garantir_silo_da_placa(PDO $pdo, int $usuarioId, int $fazendaId, string $placa): array
{
    garantir_tabelas_armazenamento($pdo);

    $stmt = $pdo->prepare(
        'SELECT a.codigo FROM armazenamentos a JOIN fazendas f ON f.id = a.fazenda_id
          WHERE f.usuario_id = :usuario AND a.dispositivo_codigo = :placa ORDER BY a.id LIMIT 1'
    );
    $stmt->execute([':usuario' => $usuarioId, ':placa' => $placa]);
    $existente = $stmt->fetchColumn();
    if ($existente !== false) {
        return ['codigo' => $existente, 'criado' => false];
    }

    $stmt = $pdo->prepare('SELECT a.codigo FROM armazenamentos a JOIN fazendas f ON f.id = a.fazenda_id WHERE f.usuario_id = :usuario');
    $stmt->execute([':usuario' => $usuarioId]);
    $usados = array_map('strtoupper', $stmt->fetchAll(PDO::FETCH_COLUMN));

    $codigo = SILO_PADRAO['codigo'];
    for ($n = 2; in_array($codigo, $usados, true) && $n < 100; $n++) {
        $codigo = sprintf('SILO-%02d', $n);
    }

    $pdo->prepare(
        'INSERT INTO armazenamentos (fazenda_id, codigo, nome, tipo, produto, capacidade, unidade_capacidade,
                altura_util_cm, dispositivo_codigo, alerta_minimo_pct, alerta_maximo_pct)
         VALUES (:fazenda, :codigo, :nome, \'silo\', :produto, :cap, :unidade, :altura, :placa, 15, 95)'
    )->execute([
        ':fazenda' => $fazendaId,
        ':codigo'  => $codigo,
        ':nome'    => SILO_PADRAO['nome'],
        ':produto' => SILO_PADRAO['produto'],
        ':cap'     => SILO_PADRAO['capacidade'],
        ':unidade' => SILO_PADRAO['unidade'],
        ':altura'  => SILO_PADRAO['altura_cm'],
        ':placa'   => $placa,
    ]);

    return ['codigo' => $codigo, 'criado' => true];
}

function calcular_leitura_armazenamento(array $arm, ?float $distanciaCm, ?float $pesoKg): array
{
    $nivel = null;
    $altura = (float) ($arm['altura_util_cm'] ?? 0);
    $capacidade = (float) $arm['capacidade'];

    if ($distanciaCm !== null && $altura > 0) {
        $nivel = max(0.0, min(100.0, ($altura - $distanciaCm) / $altura * 100));
    } elseif ($pesoKg !== null && $arm['unidade_capacidade'] === 'tonelada' && $capacidade > 0) {
        $nivel = max(0.0, min(100.0, ($pesoKg / 1000) / $capacidade * 100));
    } elseif ($pesoKg !== null && $arm['unidade_capacidade'] === 'saca' && $capacidade > 0) {
        $nivel = max(0.0, min(100.0, ($pesoKg / 60) / $capacidade * 100));
    }

    $volume = $nivel === null ? null : round($capacidade * $nivel / 100, 2);

    // Peso estimado pelo volume quando não há célula de carga (grãos: capacidade em t/sacas).
    if ($pesoKg === null && $volume !== null) {
        if ($arm['unidade_capacidade'] === 'tonelada') {
            $pesoKg = $volume * 1000;
        } elseif ($arm['unidade_capacidade'] === 'saca') {
            $pesoKg = $volume * 60;
        }
    }

    return [
        'nivel_pct' => $nivel === null ? null : round($nivel, 2),
        'volume'    => $volume,
        'peso_kg'   => $pesoKg === null ? null : round($pesoKg, 2),
    ];
}

function gravar_leitura_armazenamento(PDO $pdo, array $arm, array $dados, string $origem): array
{
    $distancia = isset($dados['distancia_cm']) && is_numeric($dados['distancia_cm']) ? (float) $dados['distancia_cm'] : null;
    $peso = isset($dados['peso_kg']) && is_numeric($dados['peso_kg']) ? (float) $dados['peso_kg'] : null;
    $temperatura = isset($dados['temperatura']) && is_numeric($dados['temperatura']) ? (float) $dados['temperatura'] : null;
    $umidade = isset($dados['umidade_graos']) && is_numeric($dados['umidade_graos']) ? (float) $dados['umidade_graos'] : null;

    if ($distancia === null && $peso === null && $temperatura === null && $umidade === null) {
        responder(422, ['sucesso' => false, 'mensagem' => 'Envie distancia_cm, peso_kg, temperatura ou umidade_graos.']);
    }
    if (($distancia !== null && ($distancia < 0 || $distancia > 10000))
        || ($peso !== null && ($peso < 0 || $peso > 100000000))
        || ($temperatura !== null && ($temperatura < -40 || $temperatura > 125))
        || ($umidade !== null && ($umidade < 0 || $umidade > 100))) {
        responder(422, ['sucesso' => false, 'mensagem' => 'Leitura fora da faixa válida.']);
    }

    $calc = calcular_leitura_armazenamento($arm, $distancia, $peso);

    $pdo->prepare(
        'INSERT INTO leituras_armazenamento (armazenamento_id, distancia_cm, nivel_pct, volume, peso_kg, temperatura, umidade_graos, origem)
         VALUES (:arm, :dist, :nivel, :volume, :peso, :temp, :umid, :origem)'
    )->execute([
        ':arm' => $arm['id'], ':dist' => $distancia, ':nivel' => $calc['nivel_pct'], ':volume' => $calc['volume'],
        ':peso' => $calc['peso_kg'], ':temp' => $temperatura, ':umid' => $umidade, ':origem' => $origem,
    ]);

    return $calc + ['distancia_cm' => $distancia, 'temperatura' => $temperatura, 'umidade_graos' => $umidade];
}
