<?php
declare(strict_types=1);

require_once __DIR__ . '/../lib/api.php';
require_once __DIR__ . '/../lib/iot.php';
require_once __DIR__ . '/../lib/gestao.php';        // plano (silos são do Plano Pro)
require_once __DIR__ . '/../lib/armazenamento.php';

// GET [?fazenda_id=N]: resumo da Gestão da Fazenda (propriedades, talhões, safras e
// leituras reais dos sensores IoT das placas ESP32 do produtor).
// Acesso restrito a produtores/administradores; a regra é validada aqui, não só no menu.
// Somente leitura. O painel consulta esta rota a cada poucos segundos.
exigir_metodo('GET');
$usuarioId = exigir_sessao();

try {
    require_once __DIR__ . '/../config/conexao.php';

    exigir_produtor($pdo, $usuarioId);

    $stmt = $pdo->prepare('SELECT id, nome, localizacao, area_total FROM fazendas WHERE usuario_id = :usuario ORDER BY nome');
    $stmt->execute([':usuario' => $usuarioId]);
    $fazendas = array_map(fn(array $f): array => [
        'id'          => (int) $f['id'],
        'nome'        => $f['nome'],
        'localizacao' => $f['localizacao'],
        'area_total'  => (float) $f['area_total'],
    ], $stmt->fetchAll());

    $ids = array_column($fazendas, 'id');

    // Filtro opcional por propriedade (só vale se pertencer ao usuário).
    $filtro = filter_var($_GET['fazenda_id'] ?? null, FILTER_VALIDATE_INT, ['options' => ['min_range' => 1]]);
    if ($filtro !== false && in_array($filtro, $ids, true)) {
        $ids = [$filtro];
    }

    $resumo = ['propriedades' => count($fazendas), 'talhoes' => 0, 'safras_ativas' => 0, 'dispositivos' => 0];
    $sensores = [];
    $atuadores = [];
    $dispositivos = [];
    $silos = [];

    if ($ids) {
        $marcadores = implode(',', array_fill(0, count($ids), '?'));

        $stmt = $pdo->prepare("SELECT COUNT(*) FROM talhoes WHERE fazenda_id IN ($marcadores)");
        $stmt->execute($ids);
        $resumo['talhoes'] = (int) $stmt->fetchColumn();

        $stmt = $pdo->prepare("SELECT COUNT(*) FROM safras WHERE status = 'em_andamento' AND fazenda_id IN ($marcadores)");
        $stmt->execute($ids);
        $resumo['safras_ativas'] = (int) $stmt->fetchColumn();

        // Sensores na ordem do catálogo (tipos desconhecidos vão para o fim).
        $tipos = tipos_da_placa();
        $marcadoresTipo = implode(',', array_fill(0, count($tipos), '?'));

        $stmt = $pdo->prepare(
            "SELECT s.id, s.tipo_sensor, s.codigo_esp32, s.status
               FROM sensores_iot s
              WHERE s.fazenda_id IN ($marcadores)
              ORDER BY SUBSTRING_INDEX(s.codigo_esp32, ':', 1),
                       FIELD(s.tipo_sensor, $marcadoresTipo) = 0,
                       FIELD(s.tipo_sensor, $marcadoresTipo),
                       s.id"
        );
        $stmt->execute([...$ids, ...$tipos, ...$tipos]);
        $linhasSensores = $stmt->fetchAll();

        // Últimas leituras de cada sensor (a mais recente primeiro). Compatível com MySQL 5.7.
        $historico = $pdo->prepare(
            'SELECT valor_leitura, data_hora, TIMESTAMPDIFF(SECOND, data_hora, NOW()) AS segundos
               FROM leituras_iot
              WHERE sensor_id = :sensor
              ORDER BY data_hora DESC, id DESC
              LIMIT ' . IOT_LEITURAS_HISTORICO
        );

        foreach ($linhasSensores as $s) {
            $historico->execute([':sensor' => $s['id']]);
            $leituras = $historico->fetchAll();
            $ultima = $leituras[0] ?? null;

            // Relé (0/1): vai para "atuadores", com o estado real informado pela placa.
            if (str_starts_with($s['tipo_sensor'], PREFIXO_ATUADOR)) {
                $chave = substr($s['tipo_sensor'], strlen(PREFIXO_ATUADOR));
                $atuadores[] = [
                    'id'                 => $chave,
                    'nome'               => ATUADORES_ESTACAO[$chave]['nome'] ?? $chave,
                    'rele'               => ATUADORES_ESTACAO[$chave]['rele'] ?? null,
                    'codigo'             => codigo_placa_do_sensor($s['codigo_esp32']),
                    'ligado'             => $ultima ? ((float) $ultima['valor_leitura']) >= 0.5 : null,
                    'segundos_sem_sinal' => $ultima ? max(0, (int) $ultima['segundos']) : null,
                ];
                continue;
            }

            $catalogo = SENSORES_ESTACAO[$s['tipo_sensor']] ?? null;

            $sensores[] = [
                'id'                 => (int) $s['id'],
                'tipo'               => $s['tipo_sensor'],
                'nome'               => $catalogo['nome'] ?? null,
                'unidade'            => $catalogo['unidade'] ?? null,
                'codigo'             => codigo_placa_do_sensor($s['codigo_esp32']),
                'status'             => $s['status'],
                'valor'              => $ultima ? (float) $ultima['valor_leitura'] : null,
                'ultima_leitura'     => $ultima['data_hora'] ?? null,
                'segundos_sem_sinal' => $ultima ? max(0, (int) $ultima['segundos']) : null,
                // Da mais antiga para a mais recente, para o gráfico do card.
                'historico'          => array_reverse(array_map(fn(array $l): float => (float) $l['valor_leitura'], $leituras)),
            ];
        }

        $stmt = $pdo->prepare(
            "SELECT d.codigo, d.nome, d.fazenda_id, d.ultima_comunicacao,
                    TIMESTAMPDIFF(SECOND, d.ultima_comunicacao, NOW()) AS segundos_sem_sinal
               FROM dispositivos_iot d
              WHERE d.usuario_id = ? AND d.fazenda_id IN ($marcadores)
              ORDER BY d.nome, d.id"
        );
        $stmt->execute([$usuarioId, ...$ids]);
        $dispositivos = array_map(fn(array $d): array => [
            'codigo'             => $d['codigo'],
            'nome'               => $d['nome'],
            'fazenda_id'         => (int) $d['fazenda_id'],
            'ultima_comunicacao' => $d['ultima_comunicacao'],
            'segundos_sem_sinal' => $d['segundos_sem_sinal'] === null ? null : max(0, (int) $d['segundos_sem_sinal']),
        ], $stmt->fetchAll());

        // Silos com a última leitura (Plano Pro). Ficam só na Gestão da Fazenda, sem
        // mexer nos anúncios do marketplace.
        // Opcional: qualquer erro aqui não derruba o painel dos sensores.
        try {
            $plano = plano_do_usuario($pdo, $usuarioId);
            if ($plano !== null && in_array('silos', RECURSOS_POR_PLANO[$plano], true)) {
                garantir_tabelas_armazenamento($pdo);
                $stmt = $pdo->prepare(
                    "SELECT a.id, a.codigo, a.nome, a.produto, a.capacidade, a.unidade_capacidade, a.dispositivo_codigo,
                            a.alerta_minimo_pct, a.alerta_maximo_pct
                       FROM armazenamentos a
                      WHERE a.fazenda_id IN ($marcadores)
                      ORDER BY a.nome, a.id"
                );
                $stmt->execute($ids);
                $linhasSilos = $stmt->fetchAll();

                $leiturasSilo = $pdo->prepare(
                    'SELECT nivel_pct, volume, peso_kg, temperatura, data_hora, TIMESTAMPDIFF(SECOND, data_hora, NOW()) AS segundos
                       FROM leituras_armazenamento WHERE armazenamento_id = :id
                      ORDER BY data_hora DESC, id DESC LIMIT ' . IOT_LEITURAS_HISTORICO
                );

                foreach ($linhasSilos as $a) {
                    $leiturasSilo->execute([':id' => $a['id']]);
                    $leituras = $leiturasSilo->fetchAll();
                    $u = $leituras[0] ?? null;
                    $silos[] = [
                        'id'                 => (int) $a['id'],
                        'codigo'             => $a['codigo'],
                        'nome'               => $a['nome'],
                        'produto'            => $a['produto'],
                        'capacidade'         => (float) $a['capacidade'],
                        'unidade'            => $a['unidade_capacidade'],
                        'placa'              => $a['dispositivo_codigo'],
                        'alerta_minimo_pct'  => (float) $a['alerta_minimo_pct'],
                        'alerta_maximo_pct'  => (float) $a['alerta_maximo_pct'],
                        'nivel_pct'          => $u && $u['nivel_pct'] !== null ? (float) $u['nivel_pct'] : null,
                        'volume'             => $u && $u['volume'] !== null ? (float) $u['volume'] : null,
                        'peso_kg'            => $u && $u['peso_kg'] !== null ? (float) $u['peso_kg'] : null,
                        'temperatura'        => $u && $u['temperatura'] !== null ? (float) $u['temperatura'] : null,
                        'segundos_sem_sinal' => $u ? max(0, (int) $u['segundos']) : null,
                        'historico'          => array_reverse(array_values(array_filter(
                            array_map(fn(array $l) => $l['nivel_pct'] === null ? null : (float) $l['nivel_pct'], $leituras),
                            fn($v) => $v !== null
                        ))),
                    ];
                }
            }
        } catch (Throwable $erroSilos) {
            error_log('[MARKETPLACE_GESTAO_RESUMO_SILOS] ' . $erroSilos->getMessage());
            $silos = [];
        }

        // Placas distintas (cada ESP32 traz vários sensores).
        $resumo['dispositivos'] = count(array_unique(array_merge(
            array_column($sensores, 'codigo'),
            array_column($atuadores, 'codigo'),
            array_column($dispositivos, 'codigo')
        )));
    }

    responder(200, [
        'sucesso'      => true,
        'fazendas'     => $fazendas,
        'resumo'       => $resumo,
        'sensores'     => $sensores,
        'atuadores'    => $atuadores,
        'dispositivos' => $dispositivos,
        'silos'        => $silos,
    ]);
} catch (Throwable $erro) {
    error_log('[MARKETPLACE_GESTAO_RESUMO] ' . $erro->getMessage());
    responder(500, ['sucesso' => false, 'mensagem' => 'Não foi possível carregar a Gestão da Fazenda.']);
}
