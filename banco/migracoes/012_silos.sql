-- Migração 012 — Silos (armazenamentos) da Gestão da Fazenda
--
-- O módulo Silos (IoT) da Gestão Rural já existia no código, mas as tabelas dele nunca
-- tinham sido criadas em nenhum arquivo SQL. Esta migração cria:
--
--   fazendas 1─N armazenamentos 1─N leituras_armazenamento
--
-- Conectar um ESP32 (Gestão da Fazenda > Conectar ESP32) já cria o silo SILO-01 ligado à placa
-- (backend/iot/dispositivos.php). O silo NÃO mexe no estoque dos anúncios do marketplace.
--
-- O backend também cria estas tabelas sozinho no primeiro uso
-- (garantir_tabelas_armazenamento em backend/lib/armazenamento.php). Rodar este arquivo
-- no phpMyAdmin é opcional, mas recomendado. Pode rodar mais de uma vez.
--
-- ANTES DE EXECUTAR em um servidor: faça backup do banco.

CREATE TABLE IF NOT EXISTS `armazenamentos` (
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
) ENGINE=InnoDB DEFAULT CHARSET=utf8 COLLATE=utf8_unicode_ci;

CREATE TABLE IF NOT EXISTS `leituras_armazenamento` (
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
) ENGINE=InnoDB DEFAULT CHARSET=utf8 COLLATE=utf8_unicode_ci;
