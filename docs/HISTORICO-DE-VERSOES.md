# Histórico de versões publicadas

Site: **https://buzzcodex.com.br** (HostGator, cPanel, pasta `public_html`)
Repositório: **github.com/Dahavid17/TCC**, ramo `main` (conta da escola; não usar a conta pessoal).

Cada publicação no site tem:
- um **commit** no GitHub (o código exato que foi para o ar);
- uma **etiqueta (tag)** `publicado-AAAA-MM-DD-assunto`, que marca o estado do site naquele momento;
- uma **pasta de backup** no servidor (`/home2/buzzcodexcom/backup-…`) com os arquivos *antigos* que foram substituídos.

Para voltar atrás, veja **COMO-PUBLICAR.md → "Voltar uma versão"**.

---

## Publicações (mais recente primeiro)

| Data | Tag | Commit | O que mudou | Backup no servidor |
|---|---|---|---|---|
| 02/12 | `publicado-2026-12-02-fazenda3d-silo` | `8a506a9` | **Fazenda 3D e estação de exemplo com silo, gás e relés:** a "Estação da estufa (exemplo)" ganha o card de gás/fumaça e o silo de exemplo (Plano Pro, "Silo de grãos (exemplo)"), com o exaustor baixando o gás; a cena 3D ganha o silo com HC-SR04 e indicador de nível (grupo Armazenagem, só no Pro), o marcador de gás (MQ-2), o painel dos 4 relés, aspersores da irrigação, luzes de cultivo, exaustor com alarme e ventilador da estufa, que seguem o estado real dos relés ou o da Automação da página; textos dos planos atualizados. Pacote 3D refeito (`npm run build:widget`). Enviados: `frontend/js/gestao-demo.js`, `frontend/js/gestao-fazenda.js`, `frontend/js/planos-catalogo.js`, `frontend/js/planos.js`, `frontend/pages/gestao-fazenda.html`, `frontend/pages/planos.html`, `frontend/vendor/fazenda-3d/fazenda-3d.js`, `frontend/vendor/fazenda-3d/fazenda-3d.css` (conferidos idênticos ao commit, SHA-256; pastas voltaram para 0555). Antes do envio os 8 arquivos do servidor estavam iguais ao `5dd43eb`. | `backup-fazenda3d-silo-2026-12-02` |
| 01/12 | `publicado-2026-12-01-iot-gas-reles` | `4d9bdb4` | **IoT da maquete nova: gás MQ-2, estado real dos 4 relés e silo com 21 cm:** a placa envia `gas` (% da escala) e `atuadores` (irrigação, luz, exaustor, ventilação), gravados como sensores 0/1 `atuador_*` (sem migração); `resumo.php` devolve `atuadores` e os cards de Automação mostram o estado real do relé; card "Gás e fumaça" com alerta; silo padrão com altura útil de 21 cm; pinos novos no assistente Conectar ESP32. Enviados: `backend/lib/iot.php`, `backend/lib/armazenamento.php`, `backend/iot/receber.php`, `backend/iot/dispositivos.php`, `backend/gestao/resumo.php`, `frontend/css/gestao-planos.css`, `frontend/js/gestao-fazenda.js`, `frontend/pages/gestao-fazenda.html` (conferidos idênticos ao commit). Antes do envio os 8 arquivos do servidor estavam iguais ao `df01e13`. Firmware (`iot/maquete/maquete_esp32`) e `docs/maquete.md` ficam só no GitHub. | `backup-iot-gas-reles-2026-12-01` |
| 01/12 | `publicado-2026-12-01-silos-esp32` | `de8cb30` | **Silos na Gestão da Fazenda e assistente do Bento para conectar o ESP32:** Conectar ESP32 virou um assistente em 4 passos (preparar, sensores já marcados, código do Monitor Serial, token com o trecho do programa); no Plano Pro a placa já ganha o silo `SILO-01`; o card do silo aparece ao lado dos sensores (nível e quanto está guardado), sem mexer no estoque dos anúncios. Enviados: `backend/lib/armazenamento.php`, `backend/gestao/armazenamentos.php`, `backend/gestao/resumo.php`, `backend/iot/armazenamento_receber.php`, `backend/iot/dispositivos.php`, `frontend/css/gestao-fazenda.css`, `frontend/js/gestao-fazenda.js`, `frontend/pages/gestao-fazenda.html` (conferidos idênticos ao commit, SHA-256). Antes do envio os 8 arquivos do servidor estavam iguais ao `7a25a38` (exceto o comentário Broto/Bento já registrado no `gestao-fazenda.js`). `d664cbe` (maquete: firmware, Wokwi, guia e imagens) fica só no GitHub, não vai para o site. | `backup-silos-esp32-2026-12-01` |
| 27/11 | `publicado-2026-11-27-mascote-bento` | `205306e` | **Mascote Bento no tour:** `bento.svg` com poses; cada passo do tour (Painel e Gestão da Fazenda) tem a sua pose e ele aponta para o botão destacado; despedida com pulinhos, olhar e tchau; título sem emoji; "Dica do Bento" e "Tour do Bento". Enviados: `bento.svg`, `onboarding.css`, `onboarding.js`, `aviso-proprio-produto.js`, `inicio.html`, `gestao-fazenda.html`, `configuracoes.html` (conferidos idênticos ao commit). `gestao-fazenda.js` e `aviso-proprio-produto.css` mudaram só em comentário e não foram enviados. | `backup-mascote-bento-2026-11-27` |
| 27/11 | — | `9a9222f` (registrado em 28/11, na sincronização) | **Páginas de erro:** nova pasta `erros/` com 400, 401, 403, 404, 405, 408, 413, 429, 500, 502, 503, 504 e 505 + `erros.css`, com o mascote Bento (uma pose e uma fala por erro); `assets/img/mascote/bento.svg` enviado (só o arquivo; o onboarding com o Bento continua **não** publicado); `.htaccess` ganhou as linhas `ErrorDocument`. Conferido: arquivos idênticos aos locais (SHA-256) e endereço inexistente responde 404 com a página nova. | `backup-erros-2026-11-27` (só o `.htaccess` antigo; os demais arquivos eram novos) |
| 27/11 | — | `9a9222f` (registrado em 28/11, na sincronização) | **Legal e acessibilidade:** páginas Privacidade (LGPD), Termos de Uso, Política de Cookies e Acessibilidade; aviso de cookies (`aviso-cookies.js`, opcionais só com aceite); caixa de aceite obrigatória no cadastro (front e `backend/auth/cadastro.php`); links legais nos rodapés; nomes acessíveis nos botões só com ícone; contraste do `--text-mute` no tema claro da Home; botão "Solicitar orçamento" abre e-mail. Migração `011_aceite_termos.sql` aplicada antes dos arquivos. A troca do mascote Broto→Bento que estava na pasta local **não** foi publicada. | `backup-legal-2026-11-27` |
| 23/11 | `publicado-2026-11-23-cache` | `9d3b431` | `.htaccess`: páginas, CSS e JS vão com "Cache-Control: no-cache" (ninguém fica com versão antiga depois de publicar, sem Ctrl+F5) | `backup-cache-2026-11-23` |
| 23/11 | `publicado-2026-11-23-perfil` | `1280e22` | Perfil: cidade vem preenchida (usa o endereço do cadastro), foto não some ao salvar, nome completo no Início e na aba Produtos | `backup-perfil-2026-11-23` |
| 23/11 | `publicado-2026-11-23-seo` | `661a409` | SEO: nome "Buzz Codex" no Google, `robots.txt`, `sitemap.xml` (publicado por outra sessão) | `backup-seo-2026-11-23` |
| 23/11 | `publicado-2026-11-23-chat` | `c97d162` | Chat mostra a foto de perfil; aviso "Opa! Esse produto é seu" com o mascote Broto | `backup-chat-2026-11-23` |
| 23/11 | `publicado-2026-11-23-inicio-spam` | `9df702c` (inclui `c9380dd`) | Foto de perfil no Início; seção "Produtos" abaixo dos destaques; aviso de Spam na tela do código; cabeçalhos do e-mail | `backup-inicio-spam-2026-11-23` |
| 22/11 | `publicado-2026-11-22-promocoes` | `f17b328` | Destaques, promoções (preço riscado) e aba "Produtos" | `backup-promocoes-2026-11-22` |
| 22/11 | `publicado-2026-11-22-verificacao` | `3684cdf` | Só e-mails reais: código de 6 números | `backup-verificacao-2026-11-22` |
| 22/11 | `publicado-2026-11-22-email` | `bd55f9f` (inclui `d5c2f07`, `5e15576`) | Configurações, modo escuro, notificações no sino, intro "Buzz Codex", favicons, e-mails automáticos | `backup-email-2026-11-22` |
| 12/11 | — | `a36a651` | Planos da Gestão da Fazenda, tour no primeiro acesso | `backup-planos-2026-11-12` |
| 06/11 | — | `f0acb99` e anteriores | Fazenda 3D, sensores ESP32, chat de negociações | `backup-3d-…`, `backup-iot-…`, `backup-negociacoes-…` |
| 04/11 | — | `7804891` (registrado só em 23/11) | Página Marketplace: seção "Como funciona" (passos + vídeo) | `backup-onboarding-2026-11-04` |

### Commits só de registro (não mudam o site)
- `9a9222f` — sincronização de 28/11: o trabalho feito desde 23/11 (redesign do painel, Gestão Rural, Mercado, Histórico, recuperação de senha, páginas legais e de erro, backend novo) estava na pasta do projeto e em parte no site, mas não no GitHub. Nem tudo desse commit foi necessariamente publicado; antes de publicar algo dele, confira com o site.
- `7804891` — seção "Como funciona" do Marketplace: estava no ar desde 04/11 mas faltava no GitHub. Baixada do site sem alterações.
- `51ffac3` — `.htaccess` da raiz (redireciona `home.html` para `/`): estava no ar e faltava no GitHub.

---

## Mudanças fora dos arquivos (não voltam com um commit)

**Banco de dados** (`buzzcode_marketplace_rural`, pelo phpMyAdmin do cPanel):
- `banco/migracoes/012_silos.sql` (01/12): tabelas `armazenamentos` e `leituras_armazenamento`, criadas sozinhas pelo PHP no primeiro uso do módulo de silos (`garantir_tabelas_armazenamento`). O SQL não foi rodado à mão. Para desfazer: `DROP TABLE leituras_armazenamento, armazenamentos;` (só depois de voltar os arquivos).
- `banco/migracoes/009_verificacao_email.sql`: criada sozinha pelo PHP no primeiro uso (coluna `email_verificado`, tabela `codigos_email`).
- `banco/migracoes/011_aceite_termos.sql`: aplicada em 27/11, antes de publicar o `cadastro.php` (colunas `termos_aceitos_em` e `termos_versao` em `usuarios`). Para desfazer: `ALTER TABLE usuarios DROP COLUMN termos_aceitos_em, DROP COLUMN termos_versao;`
- `banco/migracoes/010_destaques_promocoes.sql`: aplicada à mão em 22/11, **antes** de publicar os arquivos (colunas `destaque` e `preco_promocional`; 6 destaques e 3 promoções de exemplo).

**DNS** (cPanel → Zone Editor):
- SPF corrigido em 22/11 (IP do servidor incluído).
- DMARC criado em 23/11: `_dmarc` TXT `v=DMARC1; p=none;` (não bloqueia nada, só melhora a entrega).
- DKIM: já existia (`default._domainkey`), status válido.

**E-mail**: conta `avisos@buzzcodex.com.br` criada em 22/11 (remetente dos códigos e avisos).

**Dados de exemplo** (pelo próprio site): 12 produtos com fotos do Unsplash na conta de produtor "Davi" (id 34), em 23/11.

---

## O que existe no servidor e NÃO fica no GitHub (de propósito)
- `backend/config/config.local.php` — senha do banco. Nunca enviar ao GitHub (modelo: `config.example.php`).
- `uploads/` — fotos enviadas pelos usuários.
- `error_log` — registros de erro do PHP.
- `api/` — API antiga (anterior à pasta `backend/`). O site atual não usa; ficou no servidor e nunca esteve no GitHub. Não apagar sem conferir se algo externo (app/placa) ainda chama.
- `.htaccess.phpupgrader.*`, `assets.zip` — cópias criadas pelo cPanel/upload antigo.
- `docs/` no servidor é uma cópia antiga; a versão certa é a do GitHub.

## Pastas do repositório que NÃO vão para o site
`marketplace-src/` (cópia antiga), `fazenda-3d/` (código-fonte; o site usa `frontend/vendor/fazenda-3d/`), `video-src/`, `iot/`, `deploy-*/`, `docs/`, `.claude/`.

## Fora deste projeto
- `planilha-pedidos/` e `catalogo/` na pasta do computador são do **catálogo** (conta pessoal davi17dev), não do TCC. Não enviar para este repositório.
