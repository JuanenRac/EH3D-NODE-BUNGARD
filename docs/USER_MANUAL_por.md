# EH3D-NODE-BUNGARD: manual do utilizador

[English](USER_MANUAL.md) · [Español](USER_MANUAL_spa.md) · [Deutsch](USER_MANUAL_deu.md) · [Français](USER_MANUAL_fra.md) · [Italiano](USER_MANUAL_ita.md) · [日本語](USER_MANUAL_jpn.md) · [中文](USER_MANUAL_zho.md) · **Português**

**[Guia de cablagem e gravação](WIRING_AND_FLASHING_por.md)**

Firmware para um ESP32-S3 que toma o lugar do PC na porta RS-232 da unidade de controlo de um berbequim e fresadora Bungard CCD. Um programa liga-se por TCP com um token, arma a máquina e envia os bytes de um movimento; o nó coloca-os em fila e envia-os ao ritmo da linha (38400 baud 8N1). Também lê as lâmpadas, comanda uma árvore e serve um painel web. Não planeia movimentos nem guarda trabalhos próprios.

Estado: as regras são testadas num computador e as imagens compilam. **Nunca foi gravado nem executado numa placa, nem ligado a uma máquina.**

## Cablagem

**Todos os pinos e ligações seguintes são os que o código define. Nenhum foi verificado numa placa real: considere-os por confirmar e verifique-os com o esquema da placa e um multímetro.**

O nó é a extremidade DTE de um cabo DB9 direto (não null-modem). **Um pino do ESP32 é de 3,3 V e o RS-232 ronda ±12 V: nunca os ligue diretamente.** Use um conversor MAX3232 alimentado a 3,3 V. Os pinos 7 e 8 estão unidos dentro da unidade de controlo; o 2 e o 6 não se ligam.

| DB9 | Sinal | GPIO |
|---|---|---|
| 3 | TXD | 17 |
| 4 | DTR | 15 |
| 1 | DCD | 16 |
| 9 | RI | 21 |
| 5 | GND | GND |

| Sinal | GPIO | Significado |
|---|---|---|
| HOME X / Y / Z | 1 / 2 / 7 | Eixo no fim de curso. |
| ENABLE / TOOL | 8 / 38 | Máquina ativa; ferramenta (nunca vista acesa). |
| Spindle PWM | 4 | PWM a 2000 Hz para um conversor PWM para 0-10 V. |
| Run FWD / REV | 5 / 6 | Marcha em frente e atrás, nunca ambas. |
| E-stop | — | Sem pino predefinido nas placas S3; escolha-o nas definições. |
| RS-485 TX/RX/DE | — | Só para `spindle.drive = modbus`; sem pinos predefinidos nas placas S3. |

- Leia cada lâmpada através de um transístor (10 k à base de um NPN, coletor no pino): uma lâmpada acesa põe o pino em baixo. Não ponha o LED de um optoacoplador diretamente sobre uma lâmpada.
- Nunca ligue um pino diretamente à entrada do variador: transístor, optoacoplador ou relé, com uma resistência que o mantenha desligado durante o reinício. Massa comum com o conversor e o variador.
- O botão de paragem deve ter dois contactos: um corta a marcha da árvore e a ativação sem qualquer microcontrolador (uma placa de suporte que é apenas um desenho), o outro chega ao nó como anel normalmente fechado à massa numa entrada protegida.
- Placas: `s3-eth` (Waveshare ESP32-S3-ETH, W5500 nos GPIO 9-14), `s3-wifi` (ESP32-S3-WROOM-1 N16R8). `p4-eth` é experimental, tem outra tabela de pinos e as saídas de máquina ficam desligadas até ativar `pinout.enabled`.

## Primeira configuração

1. Obtenha a imagem da placa (`s3-eth` ou `s3-wifi`) na release ou compile-a com ESP-IDF 5.5.5. `-complete.bin` grava-se no endereço 0 por cabo; `-app.bin` é a que o painel aceita. Ainda nenhuma imagem foi gravada numa placa.
2. Na página Máquina defina o token de acesso da ligação de controlo (8 a 64 caracteres imprimíveis). Sem ele o nó recusa ser comandado.
3. Um nó sem utilizadores abre a rede Wi-Fi `EH3D-SETUP-xxxxxx`. A sua palavra-passe é o código de configuração, mostrado apenas na consola USB (repetido a cada 15 s).
4. Ligue-se, abra `http://192.168.4.1/`, introduza o código e crie o administrador.
5. Defina a ligação (cabo ou a Wi-Fi a que se junta) e o nome do nó.

Manter BOOT 8 s nos primeiros 30 s após ligar apaga definições e utilizadores.

## Painel web

HTTP na porta 80 e HTTPS na 443 com um certificado que o próprio nó cria (modo `http`, `both` ou `https`; por predefinição `both`). Oito idiomas. Funções: administrador (tudo) e leitor (só lê). Palavras-passe erradas são travadas e pedidos de redes não permitidas (`admin_sources`) são recusados.

| Página | Significado |
|---|---|
| Status | Ligação, fila, lâmpadas, linhas de entrada, árvore; a única ação sobre a máquina é o **botão de paragem** (qualquer pessoa com sessão iniciada). A página avisa quando a entrada de paragem está premida e quando o variador do eixo-árvore não responde. |
| Machine | Quatro cartões: Ligação, Unidade de controlo, Lâmpadas, Árvore. Pinos, porta e fila aplicam-se após reinício. |
| Network | Ethernet ou Wi-Fi, DHCP ou endereço fixo, nome de anfitrião, ponto de acesso, redes de reserva. |
| Users | Criar, alterar e eliminar utilizadores e funções; alterar a própria palavra-passe (8 a 64 caracteres). |
| Firmware | As duas ranhuras de firmware; carregar uma imagem, instalar a partir da release do GitHub, mudar ou copiar ranhura. |
| Log | O registo do nó. |
| System | Reinício, reposição de fábrica, reinício periódico, fuso horário e NTP, exportar e importar definições (a exportação contém segredos: guarde-a em privado). |
| Help | Um tópico de ajuda por página. |

**Algumas ações pedem novamente a palavra-passe.** A sessão aberta não basta para: criar um utilizador, alterar qualquer palavra-passe (a própria também), tornar alguém administrador, repor o nó de fábrica ou alterar a entrada de paragem (`estop.*`), o que uma paragem e um reinício enviam (`stop.*`), os pinos e a sua cablagem (`pinout.enabled`, `uart.*`, `lamps.*`, `spindle.*`, `rs485.*`, `vfd.*` exceto `poll_ms`), os limites da ligação para silêncio, esvaziamento e travão de tokens (`idle_ms`, `max_drain_s`, `max_bad_hellos`, `brake_*`), ou ativar `link.allow_open`, `link.allow_plain_token`, `link.finish_on_loss` ou `update.allow_unsigned_upload`. O nó pede a palavra-passe de quem iniciou sessão e verifica-a ele próprio (`password_again` no corpo do pedido; `current` ao alterar a própria palavra-passe). As palavras-passe erradas contam para o mesmo limite do início de sessão, e a palavra-passe nunca é guardada nem registada. Também é pedida para exportar as definições (o ficheiro contém os segredos; `POST /api/v1/config/export`), eliminar um utilizador, alterar o token de acesso (`link.token`) e alterar uma definição de rede (`uplink`, `ip.*`, `ap.*`, `sta.*`, `node.id`, `node.hostname`, `web.*`, `link.port`). A paragem da máquina nunca a pede. As restantes definições são guardadas como antes, tal como retirar um direito. Também é pedida para ativar `update.server_enabled` e para alterar `update.server_key`.

## Interfaces

Ligação de controlo: uma ligação TCP, porta 5800, tramas `0xB5 | tipo | comprimento | dados | CRC-16`. Não é cifrada; o token é provado por HMAC e nunca enviado, cada trama é selada com um contador. Um programa de cada vez.

| Trama | Significado |
|---|---|
| `0x0A HelloMac` | Início de sessão: HMAC-SHA256 do nonce do Challenge. |
| `0x0B Sealed` | Todas as tramas seguintes, com contador e etiqueta. |
| `0x02 Arm / 0x03 Disarm` | Permitir ou não movimentos; Disarm esvazia a fila. |
| `0x05 Write` | Bytes para a unidade de controlo, só armado. |
| `0x06 Abort` | Esvazia a fila, desliga drivers e árvore, desarma. |
| `0x07 Ping` | Mantém viva uma sessão armada. |
| `0x08 Spindle` | Velocidade e sentido, opcionalmente no fim da fila. |
| `0x09 StopOnHome` | Descartar a fila quando acender a lâmpada HOME dos eixos escolhidos. |
| `0x81-0x86` | Info, Status (a cada 200 ms), Rx, Error, HomeSeen, Challenge. Detalhes em PROTOCOL.md. |

API do painel (utilizador autenticado). Nunca move a máquina; `machine/stop` apenas a para.

```text
GET  /api/v1/session status wifi/scan config machine machine/status machine/pins users log ota/progress ota/copy ota/check
POST /api/v1/setup login logout users config/export reboot factory-reset time machine/stop ota ota/signature ota/switch ota/copy ota/install ota/check
PUT  /api/v1/config machine account users/{name}
DELETE /api/v1/users/{name}
```

**Atualização enviada pelo EH3D-SERVER** (desligada de fábrica): `GET /api/v1/server-update` e `POST /api/v1/server-update/image`, sem iniciar sessão. Cada pedido leva uma prova feita com a chave deste nó e um número de utilização única. A imagem só é instalada com a assinatura das versões publicadas, para esta placa e mais recente, e é recusada com a máquina armada. No modo `https` estas duas rotas só respondem por HTTPS: registe o nó no EH3D-SERVER com o esquema `https` e confirme a impressão digital do seu certificado. Testado apenas num computador.

## Definições

Editam-se no painel e ficam em flash. As chaves estão sob `machine.`.

| Chave | Predefinição | Significado |
|---|---|---|
| `stop.drop_tx_fifo` | `off` | Uma paragem esvazia a FIFO de transmissão antes de `0xC0` (não experimentado numa placa; pede a palavra-passe; aplica-se ao reiniciar). |
| `stop.safe_state_on_restart` | `off` | `0xC0` no arranque do nó e antes de reiniciar (não experimentado numa placa; pede a palavra-passe; aplica-se ao reiniciar). |
| `link.port` | `5800` | Porta TCP da ligação. |
| `link.token` | — | Token de acesso, só escrita. |
| `link.allow_open` | `off` | Aceitar controlo sem token (só bancada). |
| `link.allow_plain_token` | `off` | Aceitar também o token em claro. |
| `link.idle_ms` | `3000` | Uma sessão armada calada este tempo é parada. |
| `link.hello_timeout_ms` | `5000` | Fecha-se uma ligação sem Hello válido. |
| `link.max_bad_hellos` | `5` | Hellos errados antes de fechar (0: sem limite). |
| `link.queue_bytes` | `262144` | Bytes que o nó pode reter. |
| `link.finish_on_loss` | `off` | Se o programa desaparecer, terminar o trabalho em fila em vez de parar. |
| `link.max_drain_s` | `600` | Tempo máximo sozinho, s. |
| `uart.rs232_inverted` | `on` | O conversor inverte as linhas de controlo. |
| `lamps.active_low` | `on` | Uma lâmpada acesa põe o pino em baixo. |
| `spindle.max_rpm` | `24000` | Velocidade com sinal máximo; 0: sem árvore. |
| `spindle.reverse_delay_ms` | `3000` | Tempo parado antes de inverter. |
| `spindle.dir_single` | `off` | Uma linha de marcha e uma de sentido. |
| `spindle.drive` | `analog` | `analog` ou `modbus` (tramas não confirmadas). |
| `estop.enabled` | `off` | Ler a entrada de paragem física. |
| `pinout.enabled` | `on (s3) / off (p4)` | Interruptor geral dos pinos de máquina. |
| `selfcheck.enabled` | `on` | Autoverificação do nó. |
| `update.allow_unsigned_upload` | `off` | Aceitar imagem carregada sem assinatura (só bancada). |
| `update.server_enabled` | `off` | Aceitar uma atualização enviada pelo EH3D-SERVER (pede a palavra-passe para ativar). |
| `update.server_key` | - | Chave que o EH3D-SERVER criou para este nó, 64 caracteres hexadecimais; só de escrita. |

## Segurança e comportamento de paragem

- Nada é aceite antes de um início de sessão válido, e bytes só armado.
- Uma sessão armada calada ou caída (3 s) esvazia a fila, envia `0xC0` (drivers desligados) e põe a árvore a 0, salvo `finish_on_loss`.
- Até 128 bytes já na FIFO de transmissão (cerca de 33 ms) ainda saem após uma paragem. Com `stop.drop_tx_fifo` (ou a opção de compilação `EH3D_STOP_DROPS_TX_FIFO`) ativo, são descartados.
- Com `estop.enabled`, uma pressão ou fio partido para árvore, fila e drivers e impede armar até soltar. Desligado de fábrica.
- A árvore só arranca armada, limita-se a `max_rpm` e nunca inverte em rotação. Sem travão.
- O trinco da árvore da própria unidade de controlo é libertado em cada paragem após uso; um nó reiniciado não conhece o estado (não confirmado numa máquina).
- O nó só vê os fins de curso como lâmpadas; a referenciação depende de a unidade de controlo parar o eixo.
- **Isto não é um sistema de segurança.** A paragem que protege pessoas tem de cortar a máquina por si, sem firmware.

## Códigos de erro

Trama de erro (0x84) da ligação de controlo:

| Código | Significado |
|---|---|
| 1 | Sessão não iniciada. |
| 2 | Token errado. |
| 3 | Não armado. |
| 4 | Fila cheia: esperar. |
| 5 | Trama errada. |
| 6 | Controlo aberto recusado. |
| 7 | Tempo de inatividade esgotado. |
| 8 | Sem saída de árvore. |
| 9 | Parar a árvore antes de inverter. |
| 10 | Árvore parada há demasiado pouco para inverter. |
| 11 | O nó está a terminar o trabalho. |
| 12 | Token enviado em claro; enviar a prova. |
| 13 | Trama selada com etiqueta ou contador errados; ligação fechada. |
| 14 | Trama em claro numa sessão selada. |
| 15 | Paragem de emergência premida. |
| 16 | Bloqueado pelo travão de tokens errados. |
| 17 | Está a ser instalada uma imagem. |
| 18 | Alguém premiu o botão de paragem do painel: a máquina foi parada e desarmada. |

Códigos de autoverificação (em `selfcheck_codes`; o veredicto é `ok`, `warn` ou `fail`):

| Código | Gravidade | Significado |
|---|---|---|
| `BND-N01` | warn | Rede em baixo. |
| `BND-S01` | warn | Sem token e controlo aberto desligado: controlo recusado. |
| `BND-S02` | warn | Controlo aberto: qualquer um na rede pode mover. |
| `BND-S03` | info | Termina o trabalho se o programa sair. |
| `BND-S04` | warn | Inatividade acima do limite. |
| `BND-Q01` | warn | Fila quase cheia. |
| `BND-P01` | fail | Árvore acima da velocidade máxima. |
| `BND-P02` | info | Sem saída de árvore. |
| `BND-D01` | info | A terminar o trabalho que tem. |
| `BND-C01` | info | Pinos de máquina desligados. |
| `BND-C02` | warn | Tramas do variador RS-485 não confirmadas. |
| `BND-C03` | fail | O variador não responde: não se sabe se está parado. |
| `BND-E01` | warn | Pinos ligados mas entrada de paragem física desligada. |
| `BND-U01` | warn | Carregamentos sem assinatura aceites (definição de bancada). |

Recusas do painel web:

| Código | Significado |
|---|---|
| `403 outside_network` | O pedido vem de uma rede não permitida. |
| `403 forbidden` | A sua função não permite isto. |
| `429 too_many_attempts` | Demasiadas palavras-passe erradas; espere `wait_s` segundos. |
| `403 password_again` | Esta ação pede novamente a palavra-passe. |
| `403 wrong_password` | A palavra-passe repetida está errada. |
| `invalid` | Uma definição está errada; `problems` indica cada campo. |
| `422 would_lock_out` | A nova lista de redes permitidas deixá-lo-ia de fora. |
| `409 not_newer` | A imagem não é mais recente do que a que está a correr. |
| `wrong_firmware` | A imagem é para outra placa, ou não indica a placa (imagem antiga). |
| `409 machine_armed` | Um programa mantém a máquina armada: as definições não são guardadas e o reinício espera. |

## Resolução de problemas

| Sintoma | O que verificar ou fazer |
|---|---|
| Código de configuração desconhecido. | Ler a consola USB; é impresso a cada 15 s. |
| Nó inacessível. | Após 90 s sem endereço volta a abrir a rede de configuração. Verificar cabo ou Wi-Fi. |
| O programa é recusado. | Há token? Outro programa ligado? Ver o código de erro. |
| As definições não se guardam. | Desarmar primeiro o programa (409 `machine_armed`). |
| A unidade de controlo ignora o nó. | Verificar conversor, DTR e DCD, `rs232_inverted` e cabo direto. TXD em repouso deve ser negativo no DB9. |
| A árvore não arranca. | Armado? `max_rpm` > 0? Alimentação do conversor, massa comum, variador em controlo externo. |
| Uma imagem nova volta atrás sozinha. | Só é confirmada com painel e rede acessíveis; caso contrário o carregador recua. |

## Limites

- Uma máquina, uma árvore, um programa de cada vez.
- A ligação e o painel HTTP são para uma rede de oficina de confiança, não para a Internet.
- Fins de curso visíveis só como lâmpadas.
- As tramas RS-485 do Huanyang HY02D223B vêm de descrições públicas e não estão confirmadas.
- O carregamento verifica assinatura e versão; uma frequência mal definida à mão pode danificar uma árvore de 400 Hz.
- Não há Wi-Fi no ESP32-P4.

## Não experimentado em hardware

Tudo o que precisa de hardware:

- Gravação, primeira configuração e painel numa placa.
- A ligação a uma unidade de controlo real e qualquer movimento de eixo.
- Lâmpadas, árvore (analógica ou RS-485), entrada de paragem e fim de trabalho na perda.
- Atualização a partir do GitHub, recuo e a imagem `p4-eth`.

Antes do primeiro movimento siga HARDWARE_CHECKLIST.md, sem ferramenta e com uma mão junto ao interruptor.
