# Maquete da fazenda: lavoura, clima e silo (sem impressora 3D)

Junta os dois projetos:

- **Projeto original:** estação ESP32 com umidade do solo, temperatura, umidade do ar e luminosidade
  ([iot.md](iot.md)).
- **Projeto novo:** silo de grãos com sensor ultrassônico. O nível medido pelo sensor vira estoque
  em toneladas ou sacas, mostrado na **Gestão da Fazenda** (seção 5.1).

![Ilustração da maquete](maquete/maquete-ilustracao.svg)

- Circuito elétrico completo: [maquete/circuito-eletrico.svg](maquete/circuito-eletrico.svg)
- Prompt para gerar a foto da maquete no Gemini: [maquete/prompt-gemini.md](maquete/prompt-gemini.md)

A maquete é toda feita de papelão, MDF fino, isopor e palitos. Uma única placa ESP32 lê os
sensores das três zonas e manda os dados **direto para o site por HTTPS**. Não precisa da ponte
nem de um computador ligado, e a porta 443 não é bloqueada na rede da escola.

| Peça | Arquivo |
| --- | --- |
| Firmware da maquete | `iot/maquete/maquete_esp32/maquete_esp32.ino` |
| Simulação no Wokwi | `iot/maquete/wokwi/diagram.json` + o mesmo `.ino` com `SIMULACAO_WOKWI 1` |
| Leituras da lavoura e do clima | `backend/iot/receber.php` (já existia) |
| Leituras do silo | `backend/iot/armazenamento_receber.php` |
| Conectar placa (cria sensores + silo) | `backend/iot/dispositivos.php`, `garantir_silo_da_placa` em `backend/lib/armazenamento.php` |
| Assistente do Bento | `frontend/pages/gestao-fazenda.html` (`#modalEsp`) e `frontend/js/gestao-fazenda.js` |
| Tabelas do silo | `banco/migracoes/012_silos.sql` (o backend também as cria sozinho) |

---

## 1. Planta da maquete (vista de cima, base de 30 × 40 cm)

```
 ┌────────────────────────────────────────────────────────────┐
 │                                                            │
 │   ┌─────────┐        ┃ DHT11      LDR                ___    │
 │   │CELEIRO  │        ┃ (poste)  (no topo)          /   \   │
 │   │ ESP32   │        ┃                            | SILO |  │
 │   │ protob. │      ╭──────╮                       |milho |  │
 │   │ powerbk │      │ vaso │◄ sensor de solo       |      |  │
 │   └────┬────┘      ╰──────╯   + LED vermelho      \_____/   │
 │        │ furo                                    HC-SR04    │
 │        └──── fios por BAIXO da base ─────────── na tampa    │
 │                                                LED amarelo  │
 │  [Celeiro / Central]   [Lavoura + Estação Clima]  [Silo / Estoque]
 └────────────────────────────────────────────────────────────┘
```

A base é uma caixa baixa de papelão rígido (ou uma tampa de caixa de sapato reforçada com MDF de
3 mm) **virada de cabeça para baixo**, com a fiação toda escondida por dentro. Cubra com grama
sintética, feltro verde ou papel camurça.

## 2. Lista de materiais

### Eletrônica

| Qtd | Item | Observação |
| --- | --- | --- |
| 1 | ESP32 DevKit (30 ou 38 pinos) | o mesmo do Wokwi |
| 1 | Mini protoboard (170 ou 400 furos) | fica dentro do celeiro |
| 1 | Sensor de umidade do solo com módulo comparador (FC-28 / YL-69) | o LED do módulo acende com a terra molhada |
| 1 | DHT11 (azul) **ou** DHT22 (branco) | o código aceita os dois (`TIPO_DHT`) |
| 1 | Módulo LDR (fotoresistor) com saída AO | mantém a luminosidade do projeto original |
| 1 | HC-SR04 (sensor ultrassônico) | de preferência o **HC-SR04P**, que funciona em 3,3 V |
| 1 | Resistor de 1 kΩ + 1 resistor de 2 kΩ (ou 2 de 1 kΩ em série) | divisor do ECHO (ver seção 3) |
| 2 | LEDs (vermelho e amarelo) + 2 resistores de 220 Ω | alertas "solo seco" e "silo baixo" |
| ~25 | Jumpers macho-fêmea e macho-macho (20 cm) | |
| 1 | Power bank + cabo USB de dados | alimenta tudo, sem tomada |
| (opcional) | 1 DHT11 extra | temperatura dentro do silo (`TEM_DHT_SILO 1`) |

### Maquete

Caixa de papelão rígido ou MDF de 3 mm (30 × 40 cm), papelão ou palitos de picolé para o
celeiro, um pote plástico baixo ou vasinho para a lavoura, terra e uma muda ou planta
artificial, um palito de churrasco para o poste do clima, um pote transparente alto para o
silo, cerca de 300 g de milho de pipoca ou feijão, cola quente, fita dupla-face de espuma,
tinta acrílica, etiquetas e abraçadeiras pequenas.

**Pote do silo:** cilíndrico, com **pelo menos 8 cm de diâmetro** e de 15 a 20 cm de altura,
como um pote de mantimentos de acrílico ou de PET. Num copo estreito, o "cone" do ultrassom
bate nas paredes e a leitura fica errada.

## 3. Ligações no ESP32

O desenho completo, com os trilhos 3V3, 5V e GND da protoboard, está em
[maquete/circuito-eletrico.svg](maquete/circuito-eletrico.svg).

![Circuito elétrico](maquete/circuito-eletrico.svg)

| Zona | Sensor | Pino do sensor | ESP32 |
| --- | --- | --- | --- |
| Lavoura | Umidade do solo (módulo) | VCC / GND / **AO** | **3V3** / GND / GPIO 35 |
| Clima | DHT11 ou DHT22 | VCC / DATA / GND | 3V3 / GPIO 15 / GND |
| Clima | Módulo LDR | VCC / GND / AO | 3V3 / GND / GPIO 34 |
| Silo | HC-SR04 | VCC / GND | **5V (VIN)** / GND |
| Silo | HC-SR04 | TRIG | GPIO 5 |
| Silo | HC-SR04 | ECHO → **divisor** | GPIO 18 |
| Alerta | LED vermelho (solo seco) | ânodo (+) via 220 Ω / cátodo (−) | GPIO 19 / GND |
| Alerta | LED amarelo (silo baixo) | ânodo (+) via 220 Ω / cátodo (−) | GPIO 21 / GND |
| Silo (opcional) | DHT11 extra | VCC / DATA / GND | 3V3 / GPIO 4 / GND |

### ⚠️ Três cuidados que evitam queimar a placa

1. **ECHO do HC-SR04:** o HC-SR04 comum funciona em 5 V e devolve 5 V no ECHO, mas o ESP32
   só aguenta 3,3 V nos pinos. Use um divisor de tensão:

   ```
   ECHO ──[ 1 kΩ ]──┬── GPIO 18
                    │
                 [ 2 kΩ ]
                    │
                   GND
   ```

   Saem cerca de 3,3 V. Com o **HC-SR04P**, ligue o VCC no 3V3 e dispense o divisor.
2. **Sensor de solo e LDR em 3V3, nunca em 5 V:** a saída AO acompanha a alimentação, e 5 V
   num pino analógico estraga o ESP32.
3. **Pinos analógicos 34 e 35:** pertencem ao ADC1. Os pinos do ADC2 param de funcionar quando
   o Wi-Fi está ligado.

O pino digital **DO** do módulo de solo não é usado. O LED que vem no módulo acende sozinho
quando a terra fica molhada (gire o potenciômetro azul do módulo para ajustar o ponto).

## 4. Montagem passo a passo

1. **Base:** corte um furo de cerca de 2 cm no lugar de cada zona (celeiro, vaso, poste e
   silo). Os jumpers passam por esses furos por baixo da base. Prenda os fios no fundo com fita
   para que não puxem os sensores.
2. **Celeiro (esquerda):** monte uma casinha de papelão ou de palitos com o **telhado
   removível**, para a banca ver o ESP32. Cole a protoboard com fita de espuma, encaixe o ESP32
   e deixe o power bank ao lado, já ligado na USB. Faça um furo no piso para os fios.
3. **Lavoura (centro):** encaixe o pote num recorte da base, encha de terra e coloque a muda.
   Finque o garfo do sensor de solo e deixe a plaquinha comparadora para fora, à vista. Cole o
   LED vermelho na borda do vaso.
4. **Estação clima:** pinte um palito de churrasco, finque-o ao lado do vaso e prenda o DHT no
   topo com fita dupla-face. Cole o LDR logo abaixo, com o "olho" virado para cima.
5. **Silo (direita):** cole o pote na base. Faça dois furos de 16 mm na tampa (do tamanho dos
   "olhos" do HC-SR04) e encaixe o sensor **por cima da tampa**, com os cilindros apontando para
   o fundo e a placa por fora. É mais firme do que colar o sensor por dentro, e a tampa continua
   saindo para despejar os grãos. Cole o LED amarelo na base do silo.
6. **Acabamento:** grama sintética, cerquinha de palitos e etiquetas impressas na frente de
   cada setor ("Central ESP32", "Sensor de Solo", "Estação Clima" e "Silo / Estoque").

## 5. Configurar o site e a placa

1. **Instale a Arduino IDE** com a placa "ESP32 Dev Module" e a biblioteca
   **DHT sensor library for ESPx**. Abra `iot/maquete/maquete_esp32/maquete_esp32.ino`.
2. **Conecte a placa no site:** entre com uma conta de produtor e clique em
   *Gestão da Fazenda > Conectar ESP32*. O Bento guia em 4 passos:
   1. **Preparar:** o que você precisa ter em mãos.
   2. **Sensores:** a lista de sensores que a placa vai mandar, todos já marcados.
   3. **Código:** onde achar o código no Monitor Serial e onde colar.
   4. **Token:** o token para copiar e o trecho exato do `.ino` onde colar (`TOKEN_DISPOSITIVO`).
3. **O silo é criado sozinho.** Em conta **Plano Pro** (ou de administrador), ao conectar a
   placa o site já cria o silo `SILO-01` ligado a ela, com milho, 500 t e altura útil de 15 cm.
   Por isso use uma conta assim na apresentação. Para ajustar, abra
   *Gestão Rural > Silos (IoT)* e edite:
   - **Capacidade:** o silo **real** que a maquete representa. O site converte o nível em
     toneladas e sacas com esse número.
   - **Altura útil (cm):** a distância do sensor até o fundo do pote vazio **menos 3**. Exemplo:
     o Monitor Serial mostrou 18 cm com o pote vazio, então a altura útil é 15. Ajuste também
     `ALTURA_UTIL_CM` no código, que serve só para o LED.
4. **Wi-Fi:** use o **roteador do celular**, pois o ESP32 só se conecta em redes de
   **2,4 GHz**. Coloque o nome e a senha em `WIFI_SSID` e `WIFI_SENHA`.
5. **Calibre o sensor de solo:** abra o Monitor Serial (115200) e anote o valor "bruto" com o
   garfo no ar e depois dentro de um copo d'água. Coloque os dois valores em `SOLO_BRUTO_SECO`
   e `SOLO_BRUTO_MOLHADO`.
6. **Envie o código para a placa** e acompanhe no Serial: as linhas `[LAVOURA/CLIMA]` e
   `[SILO]` devem aparecer com `HTTP 201`.

> Não publique o `.ino` com o token preenchido (GitHub, Wokwi público etc.). Antes de subir o
> arquivo, volte o token para `COLE_AQUI_O_TOKEN_DA_PLACA`.

**Para testar sem a placa:** no Wokwi, cole o `diagram.json` desta pasta, use o mesmo `.ino`
com `SIMULACAO_WOKWI 1` e mude a distância do HC-SR04 clicando nele durante a simulação.

### 5.1 Como o site calcula o silo

A cada leitura do sensor, o site faz esta conta:

```
distância medida (cm) ──► nível % = (altura útil − distância) ÷ altura útil
nível %               ──► peso    = capacidade × nível %     (ex.: 500 t × 70 % = 350 t)
peso                  ──► sacas   = peso ÷ 60 kg               (350.000 kg ÷ 60 = 5.833 sacas)
```

O silo fica **só na Gestão da Fazenda**. O card dele aparece ao lado dos sensores, com o nível,
o gráfico e a linha "Guardado: 350 t ≈ 5.833 sacas". Os anúncios do marketplace **não** são
alterados: o estoque à venda continua sendo definido pelo produtor em Meus Produtos.

## 6. Roteiro da demonstração na banca

| Ação na maquete | O que acontece |
| --- | --- |
| Ligar o power bank | Os 2 LEDs piscam (a placa iniciou) e o celular mostra a placa "online" |
| Jogar um pouco de água no vaso | O LED do módulo acende, o LED vermelho apaga e a umidade do solo sobe no painel |
| Tapar o LDR com o dedo ou iluminar com a lanterna do celular | A luminosidade cai ou sobe |
| Segurar o DHT entre os dedos | A temperatura e a umidade do ar sobem em alguns segundos |
| Tirar a tampa do silo e despejar um punhado de milho | O nível e a quantidade guardada (t / sacas) sobem no card do silo, na Gestão da Fazenda, em 1 a 2 s |
| Retirar grãos até ficar quase vazio | O LED amarelo acende e o nível cai no painel (o aviso "Nível baixo" do site sai pelos lembretes diários) |

A placa envia o silo na hora sempre que o nível muda 1 cm ou mais. A estação manda dados a
cada 10 s.

## 7. Problemas comuns

| Sintoma | Causa provável |
| --- | --- |
| `HTTP 401` | O token ou o código da placa estão errados. Conecte a placa de novo no site |
| `HTTP 403` no silo | A conta não está no Plano Pro |
| `HTTP 200` com `"ignoradas":["SILO-01"]` | O silo não está vinculado à placa, ou o código está diferente |
| `[SILO] sem eco` | Falta o 5 V no VCC ou há um erro no divisor do ECHO. Confira também se TRIG e ECHO estão trocados |
| Silo com leitura "pulando" | O pote é estreito ou o sensor está torto. Centralize o sensor e use um pote mais largo |
| O power bank desliga sozinho | Alguns modelos desligam com consumo baixo. Teste antes ou use um modelo sem desligamento automático |
| DHT com erro | Fio solto no DATA. Alguns DHT11 "pelados" (só o sensor, com 4 pernas) precisam de um resistor de 10 kΩ entre DATA e VCC |
