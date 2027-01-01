<!-- =============================================================================
EH3D-NODE-BUNGARD
Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
GPL-3.0-or-later - see LICENSE
============================================================================= -->

<p align="center">
  <img src="images/EH3D_BANNER.svg" alt="EH3D-NODE-BUNGARD banner" width="100%">
</p>

# 📡 EH3D-NODE-BUNGARD

<p align="center"><a href="README.md">🇺🇸 English</a> | <a href="README_spa.md">🇪🇸 Español</a> | <a href="README_fra.md">🇫🇷 Français</a> | <a href="README_ita.md">🇮🇹 Italiano</a> | <a href="README_deu.md">🇩🇪 Deutsch</a> | <a href="README_zho.md">🇨🇳 中文</a> | <a href="README_jpn.md">🇯🇵 日本語</a> | 🇵🇹 <b>Português</b></p>

### Um nó ESP32-S3 que fica na caixa de uma máquina Bungard CCD, liga-se à porta RS-232 da sua unidade de controlo e deixa os programas EH3D manejar a máquina por Ethernet ou Wi-Fi, com os LED da máquina e o variador do fuso na mesma placa

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-blue.svg" alt="GPL 3.0 or later">
  <img src="https://img.shields.io/badge/Stack-C%2B%2B17%20%2B%20ESP--IDF-00599C.svg" alt="C++17 and ESP-IDF">
  <img src="https://img.shields.io/badge/Languages-8-00E5FF.svg" alt="Languages">
  <img src="https://img.shields.io/badge/Version-0.2.3-0f6cbd.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-functional-4CAF50.svg" alt="Maturity">
</p>

---

**Verificação de honestidade - o que funciona hoje:** firmware em C++17 para o ESP32-S3 (ESP-IDF 5.5) que transforma a porta RS-232 da unidade de controlo de uma máquina Bungard CCD numa porta de rede: um programa liga-se por TCP com um token de acesso, arma a máquina e envia os bytes de um movimento, que o nó põe em fila e envia para a linha ao ritmo próprio da linha. Também lê os LED da máquina (HOME X, Y e Z, ENABLE, TOOL), comanda um fuso com um sinal de velocidade de 0-10 V e linhas de marcha e sentido, e tem um painel web com menu lateral (8 línguas) para a configuração inicial, os utilizadores, a rede, a atualização e as definições da própria máquina. As regras da ligação e as definições são testadas num computador (14 programas de teste, 29367 verificações contadas) e o firmware compila sem avisos para as duas placas. **Ainda não foi gravado nem executado numa placa**, nada foi ligado a uma máquina, e a placa de suporte que reúne o conversor RS-232, as entradas dos LED e o variador do fuso é um projeto em papel.

---

> **Estado de segurança (safety) e de segurança informática:** isto não é um sistema de segurança (safety). Um nó mal ligado, ou um variador do fuso mal configurado, pode mover uma máquina ou fazer rodar uma ferramenta. O nó recusa ser controlado sem um token de acesso, só aceita bytes para a máquina enquanto um programa a armou e pára (fila esvaziada, drivers dos motores e fuso desligados) quando a sessão se cala ou a ligação cai (a menos que esteja ativa a definição opcional que o deixa terminar o trabalho que tem). Não vê os fins de curso da máquina a não ser pelos LED e a sua entrada de paragem de emergência vem desligada de fábrica: só atua depois de ativada e ligada (a placa de suporte tem lugar para um botão), nunca foi experimentada numa placa e não substitui uma paragem que corte a alimentação. O variador do fuso está à tensão da rede: ligue-o e configure-o com o manual do fabricante. O painel nunca move a máquina e recusa guardar definições enquanto um programa tem a máquina armada. O projeto é independente: não é feito, aprovado nem apoiado pela Bungard Elektronik, e os nomes de produtos aparecem só para dizer com que máquinas e variadores se destina a funcionar.

## 📋 Num relance

| | |
|---|---|
| Versão | `0.2.3` |
| Maturidade | Funcional |
| Testes | 14 programas de teste no computador (29367 verificações contadas) |
| Tecnologias | C++17, ESP-IDF 5.5, ESP32-S3 |
| Em hardware real | Não: as duas imagens de firmware compilam, mas nada foi gravado nem executado numa placa e nada foi ligado a uma máquina |

**Ir para:** [Visão geral](#-visão-geral) · [Arquitetura](#-arquitetura) · [Início rápido](#-início-rápido) · [Testes](#-testes) · [Estrutura](#-estrutura-do-repositório) · [Relacionados](#-projetos-relacionados)

## 🚦 Estado do projeto

Cada linha é uma parte deste repositório e a luz diz até onde chega hoje. É escrita com o que o repositório consegue demonstrar (testes, compilações, execuções), não com o que está previsto.

🟢 Feito e verificado · 🟡 Funciona, com limites conhecidos · 🟠 Feito a meio ou ainda por verificar · 🔴 Por fazer ou a não funcionar

| Área | Estado | O que significa aqui |
|---|---|---|
| Software | 🟡 | O firmware para o ESP32-S3 (ESP-IDF 5.5, C++17) compila sem avisos para as duas placas, Ethernet e Wi-Fi; nenhuma imagem foi gravada. |
| Testes | 🟡 | Passam 14 programas de teste no computador (`ctest`): 29367 verificações contadas na ligação, nas definições, nas regras da máquina e na base partilhada, mais a verificação dos textos do painel (450 linhas em 8 idiomas) e das pilhas das tarefas (13 tarefas). |
| Ligação de controlo | 🟡 | O protocolo com tramas (CRC, início de sessão com token, armamento, fila de bytes, paragem quando a sessão se cala) está coberto pelos testes no computador; nenhum programa falou com um nó real. |
| Painel web | 🟡 | O painel web (menu lateral, 8 línguas: configuração inicial, máquina, rede, utilizadores, atualização, registo, sistema) tem os textos verificados e é exercitado contra uma simulação do nó num navegador; nunca foi servido a partir de uma placa. |
| Fuso e LED | 🟠 | O sinal de velocidade de 0-10 V, as linhas de marcha e sentido (sem inverter enquanto roda) e as cinco entradas de LED são testados no computador; nenhum variador nem máquina foi ligado. |
| Atualizações | 🟠 | O carregamento para um dos dois espaços de firmware com reversão e confirmação é testado no computador; uma atualização nunca correu numa placa. |
| Segurança | 🟡 | Código de configuração na consola USB, token de acesso, utilizadores e papéis, HTTPS opcional e nada de secreto compilado; pára sozinho quando a ligação cai. A sua entrada de paragem de emergência vem desligada de fábrica e por experimentar numa placa, e não houve revisão independente. |
| Hardware real | 🔴 | Nenhuma placa executou este firmware, e a placa de suporte com o conversor RS-232, as entradas dos LED e o variador do fuso é apenas um projeto em papel. |
| Documentação | 🟡 | README em oito idiomas, o protocolo, o firmware, a cablagem e o projeto da placa de suporte. |

## 🎯 Visão geral

* A **ligação de controlo** (TCP, porta 5800 por omissão): um protocolo com tramas e CRC, um início de sessão com token de acesso, o armamento, uma fila de bytes para a unidade de controlo e uma paragem quando a sessão se cala ou cai. O programa envia os bytes de um movimento já espaçados e a UART do nó coloca-os na linha com exatidão, o que um adaptador USB-série não consegue fazer a alta velocidade.
* A **linha série para a unidade de controlo**: 38400 baud 8N1 através de um MAX3232, com as linhas DTR, DCD e RI do handshake. Os pinos e o facto de o transcetor inverter ou não as linhas são definições.
* Os **LED**: HOME X, HOME Y, HOME Z, ENABLE e TOOL são lidos através de um transístor separador, mostrados no estado e no painel, e um pedido pode fazer o nó abandonar o resto de uma procura assim que um eixo chega a casa, de modo que o programa já não tem de ler a linha de casa a meio do fluxo.
* O **fuso**: um PWM de velocidade para um conversor de 0-10 V (24000 rpm a sinal máximo por omissão, para um variador de frequência como o Huanyang HY02D223B) e linhas de marcha para a frente / para trás, sem mudança de sentido enquanto roda nem logo depois de parar, e uma paragem sempre que a máquina pára.
* **A paragem é a mesma em todo o lado:** cada forma de parar a máquina (Abort, Disarm, uma ligação em silêncio, a paragem no home, a paragem do painel) manda o hardware desligar o fuso seja o que for que a sessão acredite, de modo que uma paragem nunca depende de uma cópia do estado estar certa. Um teste com um modelo do fuso (um comando na fila arranca-o quando saem os bytes anteriores, um esvaziamento deita fora o que não saiu) e milhares de sequências aleatórias verifica que após qualquer paragem o fuso está desligado e nada do que fica na fila o pode arrancar.
* **Um nó que se julga a si próprio:** `GET /api/v1/machine/status` traz um veredicto (`selfcheck`: ok, warn, fail) e os códigos que o explicam (`selfcheck_codes`: a rede não está ativa, falta de token, controlo aberto ligado, um tempo de inatividade demasiado longo, a fila quase cheia, o fuso acima da sua velocidade máxima ...). Os limites são as definições `machine.selfcheck`, tomadas sem reiniciar; os códigos estão em [docs/SELF_CHECK.md](docs/SELF_CHECK.md) e um teste mantém iguais a página e o firmware. Testado num computador com um substituto do hardware; não executado numa placa.
* O **painel** (HTTP e HTTPS, 8 línguas, o menu à esquerda num ecrã largo e em cima num telemóvel): configuração inicial com um código mostrado na consola USB, utilizadores, Ethernet ou Wi-Fi, a ligação de controlo, os pinos RS-232, os LED e o fuso, um registo e atualizações por carregamento para um dos dois espaços de firmware com reversão. Nada de secreto é compilado na imagem.
* A **autoproteção**: um guarda que vigia as tarefas e a memória, um portão à porta do painel quando falta memória e a confirmação de uma imagem nova assim que o nó é alcançável.
* As **placas**: a Waveshare ESP32-S3-ETH (Ethernet W5500) e uma ESP32-S3-WROOM-1 N16R8 (Wi-Fi), uma imagem para cada uma. O projeto da placa de suporte (100 x 100 mm) está em `docs/BOARD.md`.
* As **máquinas**: a Bungard CCD MTC e a CCD/2 MTC, com a unidade de controlo de porta série do software DOS 4.6. Os dois modelos ATC não estão cobertos; os modelos XL e as máquinas posteriores têm uma unidade de controlo moderna própria.
* O **fim autónomo** (desativado por omissão, uma definição): quando o programa ou o servidor desaparece, o nó executa até ao fim os bytes que já tem na fila - incluindo os comandos de fuso em fila - e depois desliga o fuso e os drivers. A fila vive na RAM externa (até 4 MB, minutos de movimento), um limite de tempo termina-a e também um Abort e o botão de paragem do painel. O nó tem também uma entrada para um botão de paragem física (desligada de fábrica, por experimentar numa placa).

## 🧩 Papel no EH3D

O EH3D-NODE-BUNGARD é a última etapa entre os programas EH3D e a máquina: o EH3D-DRILLPRO e o EH3D-ROUTEPRO ligam-se a ele hoje, e o EH3D-SERVER fica à frente para os outros clientes. É o primeiro nó da família EH3D e as suas definições, o seu painel e o mecanismo de atualização destinam-se a ser partilhados com os nós seguintes (a base comum vive no EH3D-COMMON).

## 🏛️ Arquitetura

<p align="center">
  <img src="images/architecture.svg" alt="Arquitetura de EH3D-NODE-BUNGARD: quem o usa, o que contém e de que depende" width="100%">
</p>

Como as partes deste repositório se encaixam: quem o usa, o que contém e de que depende. A imagem é desenhada a partir de `docs/architecture.json` e verificada com o código.

## 🖼️ Capturas de ecrã

<p align="center">
  <img src="images/screenshots/panel-overview.png" alt="panel-overview" width="100%">
</p>

<p align="center"><em>A página Resumo: o nó, o seu hardware, o seu relógio, a sua flash com os dois slots de firmware e a sua rede.</em></p>

<p align="center">
  <img src="images/screenshots/panel-status.png" alt="panel-status" width="100%">
</p>

<p align="center"><em>A página Estado, no tema Forge dos outros programas EH3D.</em></p>

<p align="center">
  <img src="images/screenshots/panel-machine.png" alt="panel-machine" width="100%">
</p>

<p align="center"><em>A página Máquina: a ligação de controlo, os pinos RS-232, as lâmpadas, o fuso e o token de acesso.</em></p>

<p align="center">
  <img src="images/screenshots/panel-wifi.png" alt="panel-wifi" width="100%">
</p>

<p align="center"><em>A página Wi-Fi: a rede a que o nó se liga e até três redes de reserva para quando se perde.</em></p>

<p align="center">
  <img src="images/screenshots/panel-update.png" alt="panel-update" width="100%">
</p>

<p align="center"><em>A página Firmware: a atualização a partir do GitHub, o envio de um ficheiro e os dois slots, com a cópia de um sobre o outro.</em></p>

<p align="center">
  <img src="images/screenshots/panel-help.png" alt="panel-help" width="100%">
</p>

<p align="center"><em>A página Ajuda: um tema para cada página do painel.</em></p>

## ✨ Funcionalidades

* **Um painel com menu lateral:** sete páginas (Estado, Máquina, Rede, Utilizadores, Firmware, Registo, Sistema), o menu à esquerda num ecrã largo e em cima num telemóvel, com o idioma, o tema e o fim de sessão ao lado.
* **Uma imagem, sem segredos:** tudo o que muda de nó para nó é um documento de definições na flash editado a partir do painel; nenhuma palavra-passe, token ou rede é compilada.
* **Bytes com a temporização certa:** o programa coloca cada passo e a UART do nó envia os bytes ao ritmo próprio da linha, o que um adaptador USB não consegue manter.
* **Casa vista em direto:** os cinco LED são lidos e um pedido abandona o resto de uma procura assim que um eixo chega a casa.
* **Fuso com proteções:** velocidade limitada à máxima para que o nó foi construído, sem inverter enquanto roda nem logo depois de parar, paragem com a máquina.
* **Atualização com reversão:** uma imagem entra no espaço que não está em uso e fica em prova até o nó ser alcançável; o carregador de arranque volta atrás quando não é.
* **Atualização a partir do EH3D-SERVER:** desligada de fábrica; com a chave do nó, o servidor pode enviar uma imagem assinada, mais recente e para esta placa, nunca com a máquina armada (testado apenas num computador).
* **Cuida de si:** um guarda vigia as tarefas e a memória, e um nó sem endereço após noventa segundos reabre a rede de configuração para não ficar inalcançável.
* **O painel do nó como o têm os nós do A.R.M.O.R.:** um menu em grupos (nó, rede, sistema) com o idioma e o fim de sessão ao fundo; um Resumo (o nó, o seu hardware, o seu relógio, a sua flash e a sua rede), uma página Wi-Fi com até três redes de reserva que o nó tenta quando a principal se perde, uma Ajuda completa e uma página Acerca de e, em Firmware, a atualização a partir do GitHub (procura a versão mais recente do projeto, verifica o seu SHA-256 e instala-a no outro slot), a troca entre os dois slots e a cópia do que corre para o outro.
* **Oito línguas:** o painel web do nó fala inglês, espanhol, italiano, alemão, francês, português (de Portugal), chinês e japonês. Os códigos `pt-br` e `fr-ca` são lidos como português e francês; o código de qualquer outra língua é desconhecido e o painel mostra inglês.
* **Uma barra de guardar sempre presente e uma cópia de segurança das definições:** Guardar e Guardar e reiniciar estão sempre nas páginas com definições (desligados, com uma nota, até algo mudar), Reiniciar está sempre à mão para um administrador, e a página Sistema exporta todas as definições para um ficheiro (com as palavras-passe Wi-Fi e o token: guarde-o em privado) e importa-as de volta para os formulários sem enviar nada, de modo que cada página se guarda com o seu próprio Guardar; o id, o nome e o nome do anfitrião do nó nunca são alterados por uma importação. A página Rede edita ainda o nome, o servidor de hora, o fuso horário e o reinício periódico, e as redes Wi-Fi de reserva passam a contar como alteração e são enviadas ao guardar. Escrito para o navegador; não experimentado numa placa.

## 🔒 Segurança e proteção

| Ameaça | Defesa |
|---|---|
| Alguém na rede a comandar a máquina | a ligação recusa tudo exceto Hello até o token de acesso (8 a 64 carateres imprimíveis) estar certo; um nó sem token recusa o controlo a menos que a definição de bancada `allow_open` esteja ativa (desativada por omissão); um programa de cada vez |
| Um programa que move a máquina por acidente | os bytes só são aceites com o nó armado e só se a trama inteira couber na fila; um comando de fuso é cortado à velocidade máxima e recusado se invertesse um fuso que roda |
| Um cabo que se solta ou um programa que morre a meio de um movimento | uma sessão armada que se cala durante `idle_ms` (3000 ms por omissão) ou cuja ligação cai esvazia a fila e envia o byte de drivers desligados `0xC0`; o fuso vai a 0 rpm e, se os bytes tinham ativado o bit de marcha do fuso próprio da unidade de controlo, este é libertado a seguir (não confirmado numa máquina) |
| Alguém que chega ao painel | o primeiro administrador cria-se com um código de configuração que só aparece na consola USB; dois papéis (administrador, observador); uma palavra-passe errada é abrandada e um endereço de origem que continua a falhar é bloqueado durante algum tempo; HTTP, HTTPS ou ambos |
| Segredos no firmware ou no repositório | nada de secreto é compilado: o token, a rede e os pinos são definições na flash; o token é só de escrita no painel e na API |
| Uma escrita de definições que pára um movimento | enquanto um programa tem a máquina armada o painel recusa guardar definições (HTTP 409 `machine_armed`) e adia um reinício |
| Uma atribuição de pinos errada | os pinos que a placa reserva (flash, PSRAM, USB, o chip Ethernet) são recusados e nenhum pino pode fazer dois trabalhos |
| Uma imagem de firmware má | uma imagem de outro projeto ou um espaço vazio é recusado; uma imagem nova fica em prova e o carregador de arranque volta à anterior se o painel não arrancar ou o nó não for alcançável em cinco minutos |
| Um nó que fica sem memória ou bloqueia | um guarda vigia as tarefas e a memória interna e reinicia sem formar um ciclo; um portão à porta do painel quando falta memória |
| Alguém com o nó nas mãos | manter BOOT oito segundos nos primeiros trinta depois de ligar apaga as definições e os utilizadores (o acesso físico é um reinício por desenho) |

**O que não é defendido:** a entrada de paragem de emergência está desligada até ser ativada e ligada, e não foi experimentada numa placa; o nó só vê os fins de curso pelos LED; o firmware só é instalado com a assinatura da chave das versões EH3D (carregamento no painel, GitHub e EH3D-SERVER), a não ser que a definição de bancada `update.allow_unsigned_upload`, desligada de fábrica, deixe entrar um ficheiro carregado sem assinatura; a ligação de comando não é cifrada (o token é provado, nunca enviado, e cada ordem é selada com um contador); o certificado próprio do painel HTTPS faz o navegador avisar; nada correu numa placa e não houve revisão independente. Comunique uma vulnerabilidade em privado (ver [SECURITY.md](SECURITY.md)).

## 🔌 Interfaces

| Interface | O que é | Onde |
|---|---|---|
| Ligação de controlo | TCP, porta 5800 por omissão: tramas `0xB5, tipo, comprimento, carga, CRC-16`, Hello com o token, Arm, Write, Abort, Ping, StopOnHome, Spindle; o nó responde Info, Status (a cada 200 ms), Rx, HomeSeen e Error | [docs/PROTOCOL.md](docs/PROTOCOL.md), `core/frame.hpp`, `main/link_server.cpp` |
| Painel web | HTTP na porta 80 e HTTPS na 443 (o modo é uma definição), 8 línguas, API em `/api/v1/` (`GET`/`PUT /api/v1/machine`, `GET /api/v1/machine/status` e as rotas partilhadas da base) | [docs/NODE_FIRMWARE.md](docs/NODE_FIRMWARE.md), `main/web_server.cpp`, `panel/` |
| RS-232 para a unidade de controlo | UART a 38400 baud 8N1 através de um MAX3232, com DTR (saída), DCD e RI (entradas) | [docs/WIRING.md](docs/WIRING.md), `main/central_uart.cpp` |
| LED | HOME X, HOME Y, HOME Z, ENABLE e TOOL, cinco entradas através de um transístor separador | [docs/WIRING.md](docs/WIRING.md), `main/lamps.cpp` |
| Fuso | um PWM de velocidade para um conversor de 0-10 V e linhas de marcha para a frente / para trás | [docs/BOARD.md](docs/BOARD.md), `main/spindle.cpp` |
| Consola USB | mostra o código de configuração e aceita Improv Wi-Fi por série | `main/improv_serial.cpp` |
| Rede de configuração | o nó abre o Wi-Fi `EH3D-SETUP-xxxxxx` enquanto não tem utilizadores | [docs/NODE_FIRMWARE.md](docs/NODE_FIRMWARE.md) |

## ⚙️ Configuração

Tudo é uma definição na flash, editada a partir do painel (página Máquina), por isso uma só imagem serve para cada nó. Os valores abaixo são os de um nó nunca configurado; um valor fora de gama é recusado ao guardar.

| Definição | Por omissão | Gama | O que faz |
|---|---|---|---|
| `machine.link.port` | 5800 | de 1024 a 65535 | a porta TCP da ligação de controlo |
| `machine.link.token` | nenhum | de 8 a 64 carateres imprimíveis; só de escrita | o token de acesso; sem um o nó recusa ser controlado |
| `machine.link.allow_open` | desativado | ativado ou desativado | uma definição de bancada: aceitar controlo sem token |
| `machine.link.idle_ms` | 3000 | de 200 a 60000 | quanto tempo uma sessão armada pode estar calada antes de o nó parar |
| `machine.link.queue_bytes` | 262144 | de 1024 a 4194304 | a fila de bytes para a unidade de controlo, na RAM externa |
| `machine.link.finish_on_loss` | desativado | ativado ou desativado | terminar o trabalho que já está na fila quando o programa desaparece |
| `machine.link.max_drain_s` | 600 | de 10 a 3600 | os segundos máximos que o nó pode continuar sozinho nesse caso |
| `machine.uart.*` | tx 17, rx 18, dtr 15, dcd 16, ri 21, cts e dsr sem ligar; o transcetor inverte | um pino livre da placa, ou -1 onde é opcional | os pinos da linha série |
| `machine.lamps.*` | HOME X 1, Y 2, Z 7, ENABLE 8, TOOL 38; ativos a nível baixo | um pino livre | as cinco entradas de LED |
| `machine.spindle.max_rpm` | 24000 | de 0 a 65535 (0: sem saída de fuso) | a velocidade a sinal máximo |
| `machine.spindle.pwm_hz` | 2000 | de 100 a 40000 | a frequência do sinal de velocidade |
| `machine.spindle.reverse_delay_ms` | 3000 | de 0 a 60000 | quanto tempo o fuso tem de ter estado parado antes de poder rodar ao contrário |
| `web.mode` | `both` | `http`, `both` ou `https` | se o painel é servido na porta 80, na 443 ou em ambas |

Os pinos do fuso (PWM 4, frente 5, trás 6) também são definições. As definições que todo o nó tem (nome, acesso, ponto de acesso, endereço, relógio, idioma, reinício periódico) estão na base e descritas em [docs/NODE_FIRMWARE.md](docs/NODE_FIRMWARE.md).

## 🚀 Início rápido

Precisa de um compilador C++17 e do CMake para os testes no computador, e do ESP-IDF 5.5 (ou Docker) para o firmware.

```bash
build.bat            # the host tests (Windows)  -  ./build.sh on Linux
tools/build_node.sh s3-eth      # or s3-wifi, or p4-eth (experimental): the firmware, in the ESP-IDF container
python -I tools/ci_validate.py
```

`tools/build_node.sh s3-eth` (ou `s3-wifi`) compila uma imagem no contentor ESP-IDF; no Windows um ESP-IDF 5.5.5 instalado faz o mesmo. A imagem `dist/eh3d-node-bungard-<versão>-<placa>-complete.bin` é para UMA placa: grave-a no endereço 0 com `python -m esptool --chip esp32s3 -p COMx write_flash 0x0 <imagem>`. Depois junte-se ao Wi-Fi `EH3D-SETUP-xxxxxx` que o nó abre, abra `http://192.168.4.1/` e introduza o código de configuração que o nó mostra na sua consola USB; o token de acesso, a rede e os pinos definem-se a partir do painel. Este caminho ainda não foi seguido numa placa real.

## 🧪 Testes

Os testes no computador (`build.bat` ou `./build.sh`, depois `ctest`) são 14 programas e todos passam: `core_tests` (22947 verificações: as tramas e as regras de sessão), `test_base` (4024), `test_clock` (imprime ok), `test_settings` (434), `test_machine` (80), `test_self_check` (97), `test_shared` (627) e `test_shared_eth` (629, o perfil da placa Ethernet) - 29367 verificações contadas - mais `panel_text` (450 linhas em 8 idiomas, 349 chaves usadas, 56 códigos de erro do firmware com texto) e `task_safety` (13 tarefas, nenhuma cópia grande das definições numa pilha pequena). Cobrem o CRC e o descodificador que se ressincroniza após dano, o início de sessão com token, o armamento, a paragem por silêncio, as regras do fuso (limite, sem inversão, atraso), as definições e as suas gamas, conflitos de pinos e pinos reservados, utilizadores e sessões, o plano de rede, o relógio e JSON. O painel também foi exercitado num navegador contra `tools/panel_mock.mjs`, um nó de substituição que o serve sem placa. A CI executa `python -I tools/ci_validate.py` e os testes no computador em Linux com os avisos como erros. A compilação das duas imagens de firmware (ESP-IDF 5.5.5) faz-se à mão e não faz parte da CI; nada corre numa placa. Uma execução com semente fixa corta a ligação 150 vezes a meio do trabalho (o cabo, o programa, o Wi-Fi) e verifica de cada vez que o fuso está parado, os drivers desligados e a fila vazia, e que a ligação seguinte se identifica, arma e volta a ter os seus bytes aceites.

Autoteste para o dia em que o nó encontra o hardware: `python tools/selftest.py --host NO --token TOKEN` lê o nó (versão, estado, exportação das definições, redes de reserva, fuso, ligação de controlo) e escreve um relatório com uma linha por passo; com `--active` e uma confirmação escrita também arma a ligação, faz rodar o fuso e mede as paragens, e deixa sempre o nó parado. Os seus testes correm na CI contra um nó de brincar (`python -I -m unittest discover -s tools -p "test_*.py"`). A mesma pasta tem testes de contrato que correm sem a placa (`tools/test_link_contract.py`): as tramas, os códigos de erro e os valores por defeito da ligação de controlo face a esta documentação e, se o EH3D-DRILLPRO estiver ao lado deste repositório, face ao programa que comanda o nó. Os passos manuais estão em [docs/HARDWARE_CHECKLIST.md](docs/HARDWARE_CHECKLIST.md).

## 🏗️ Compilação e publicação

A versão vive em `eh3d.project.json` e na compilação, e cada versão tem a sua entrada em [CHANGELOG.md](CHANGELOG.md). `build.sh` / `build.bat` compilam e executam os testes no computador e `test.sh` / `test.bat` executam só os testes, cada um num painel em direto; nenhum altera a versão. As imagens de firmware saem de `tools/build_node.sh` (ou do ESP-IDF 5.5.5 no Windows) e chamam-se `eh3d-node-bungard-<versão>-<placa>-{app,complete}.bin`. As versões publicam estas imagens com as suas assinaturas; ainda não foi gravada nenhuma imagem. A atualização a partir do GitHub está construída e nunca correu contra o GitHub real numa placa; só instala uma imagem que traga a assinatura da chave das versões EH3D.

## 🩺 Resolução de problemas

| Sintoma | O que fazer |
|---|---|
| Não se consegue chegar ao nó | Um nó sem endereço após noventa segundos reabre a rede de configuração `EH3D-SETUP-xxxxxx`; junte-se a ela e defina o acesso a partir do painel. |
| O código de configuração perdeu-se | Só aparece na consola USB, a cada quinze segundos. Manter BOOT oito segundos nos primeiros trinta depois de ligar apaga as definições e os utilizadores e recomeça a configuração. |
| A ligação responde Error 1 ou 2 | Sem sessão iniciada, ou token errado: a primeira trama tem de ser Hello com o token de acesso definido no painel (página Máquina). |
| Error 3 ou 4 | Não está armado (envie primeiro Arm) ou a fila está cheia (espere que o Status mostre espaço). |
| Error 15, 16 ou 17 | Paragem de emergência (a entrada de paragem está premida: solte-a e envie Arm), bloqueado (demasiados tokens errados: espere) ou atualização em curso (está a instalar-se uma nova imagem: espere pelo reinício). |
| Error 7 | A sessão armada calou-se durante `idle_ms`: envie Ping enquanto houver um movimento longo em fila. |
| Error 9, 10 ou 11 | O fuso tem de parar antes de inverter, esteve parado pouco tempo para inverter, ou o nó está a terminar o trabalho que tem. |
| O painel recusa guardar (409 `machine_armed`) | Um programa tem a máquina armada; desarme-a ou prima o botão de paragem da página Estado, e guarde de novo. |
| O navegador avisa sobre o painel HTTPS | O nó cria o seu próprio certificado da primeira vez; use o modo `http` ou `both` numa rede de confiança, ou aceite o certificado. |

## 📂 Estrutura do repositório

<p align="center">
  <img src="images/repository-structure.svg" alt="Estrutura do repositório EH3D-NODE-BUNGARD" width="100%">
</p>

<details>
<summary>Versão em texto da árvore</summary>

```text
EH3D-NODE-BUNGARD/
├── core/
│   ├── frame.hpp session.hpp                    tramas e regras de sessão
│   ├── byte_queue.hpp drain.hpp                 fila de bytes, fim do trabalho
│   ├── node_config.hpp                          definições da máquina e pinos
│   ├── self_check.hpp                           o juízo do nó sobre si próprio, com códigos
│   ├── node_settings.hpp auth.hpp               definições, utilizadores (base)
│   ├── netplan.hpp json.hpp                     plano de rede e JSON (base)
│   └── release_assets.hpp semver.hpp            qual ficheiro de uma versão é a imagem desta placa
├── main/
│   ├── app_main.cpp link_server.cpp             arranque e ligação de controlo
│   ├── central_uart.cpp lamps.cpp               linha série e LED
│   ├── spindle.cpp machine_api.cpp              saídas do fuso, API
│   ├── web_server.cpp network.cpp               servidor do painel, rede (base)
│   ├── node_store.cpp node_guard.cpp            armazenamento, guarda (base)
│   └── github_update.cpp entropy.cpp            a atualização a partir do GitHub e a cópia de um slot
├── panel/
│   ├── index.html style.css                     a página e a disposição do menu lateral
│   └── app.js text.js                           as páginas e os textos em 8 línguas
├── tests/                                       testes no computador da ligação, das definições, da base partilhada e dos textos do painel
├── docs/                                        protocolo, firmware, cablagem, placa, códigos de autoverificação
├── tools/                                       compilação, painel, verificações, nó simulado
├── CMakeLists.txt                               o projeto ESP-IDF
├── partitions.csv                               a flash com dois espaços
├── sdkconfig.*                                  definições ESP-IDF e perfis
├── images/                                      banner e as imagens de Arquitetura e Estrutura do repositório
├── .github/                                     fluxos de CI e de publicação, modelos de issues e pull requests
├── build.sh build.bat                           compila e executa os testes no computador num painel em direto
├── eh3d.project.json                            manifesto: versão, papel, maturidade e comando de compilação
├── CHANGELOG.md                                 o que mudou em cada versão
├── AGENTS.md                                    as regras para quem altera o repositório
├── SECURITY.md SUPPORT.md                       como comunicar uma vulnerabilidade e onde perguntar
└── CONTRIBUTING.md CODE_OF_CONDUCT.md LICENSE   como contribuir, o código de conduta e a licença
```

</details>

## 🗺️ Roteiro e limites conhecidos

**Limites conhecidos hoje**

* Nada correu numa placa: nenhuma imagem foi gravada, nenhuma configuração foi feita num nó real, nenhum programa falou com um e nada foi ligado a uma máquina.
* A placa de suporte com o conversor RS-232, as entradas dos LED e o variador do fuso é um projeto em papel (`docs/BOARD.md`).
* A entrada de paragem de emergência do nó vem desligada de fábrica (a placa de suporte tem lugar para um botão) e nunca foi experimentada numa placa; o nó só vê os fins de curso pelos LED.
* A atualização a partir do GitHub está construída e nunca correu contra o GitHub real numa placa; só instala uma imagem que traga a assinatura da chave das versões EH3D. O painel foi visto num navegador contra um nó de substituição, não servido a partir de uma placa.
* O fim do trabalho retido não correu numa placa; as suas regras são testadas num computador.
* Só se pretendem as máquinas Bungard CCD MTC e CCD/2 MTC; os modelos ATC não estão cobertos.

**A seguir**

* Gravar uma imagem em cada placa, fazer a primeira configuração e verificar a ligação com a biblioteca Rust.
* Desenhar e construir a placa de suporte e ligar um variador de fuso e uma máquina.
* Experimentar numa placa a entrada da paragem física.
* Dar a prova do token no programa que comanda o nó, para que o token em claro deixe de ser aceite.

## 🌍 Idiomas

O README e os textos existem em inglês, espanhol, francês, italiano, alemão, chinês, japonês e português europeu.

## 🔗 Projetos relacionados

* [EH3D-DRILLPRO](https://github.com/JuanenRac/EH3D-DRILLPRO): o programa de furação; maneja a máquina através deste nó com `connection = node`
* [EH3D-ROUTEPRO](https://github.com/JuanenRac/EH3D-ROUTEPRO): o programa de fresagem; partilha a biblioteca do protocolo e o ficheiro de máquina
* [EH3D-COMMON](https://github.com/JuanenRac/EH3D-COMMON): as partes comuns da família EH3D; a base do firmware do nó vive lá
* [EH3D-SERVER](https://github.com/JuanenRac/EH3D-SERVER): o centro da família EH3D: executa os trabalhos dos programas e dos outros clientes na máquina através deste nó

## 📚 Documentação

* [A ligação de controlo](docs/PROTOCOL.md): tramas, início de sessão, armamento, fila, fuso, LED e as regras que param a máquina.
* [O firmware](docs/NODE_FIRMWARE.md): configuração inicial, definições, painel, atualização com reversão, memória e autoproteção.
* [Cablagem](docs/WIRING.md): a porta RS-232, os LED e o variador do fuso.
* [A placa de suporte](docs/BOARD.md): o projeto a partir do qual desenhar o esquema.
* [Piloto de fabrico](docs/FABRICATION_PILOT_por.md): o nó num projeto `.eh3d`, das fontes aos resultados de um lote (simulado).
* [Registo de alterações](CHANGELOG.md)
* [Âmbito](docs/SCOPE.md): para que serve o programa, o que não fará e o que nunca decide.
* [Requisitos](docs/REQUIREMENTS.md): o registo das capacidades, o estado de cada uma e o teste que a mostra.
* [Estado](docs/STATUS.md): o que existe, o que falta e o que continua em aberto.
* [Ainda não](docs/NOT_YET.md): boas ideias que ficam fora desta versão.
* [Regras para alterar o repositório](AGENTS.md): as regras para quem altera o repositório.

## 🤝 Contribuir e comunidade

* Antes de um pull request execute os testes no computador (`./build.sh` ou `build.bat`) e `python -I tools/ci_validate.py`: tudo tem de passar. Consulte [CONTRIBUTING.md](CONTRIBUTING.md) e o [código de conduta](CODE_OF_CONDUCT.md).
* O README existe em oito idiomas: uma alteração ao texto faz-se nos oito ficheiros, e as duas imagens são desenhadas a partir de `docs/architecture.json` e `docs/structure.json` com `tools/make_architecture.py` e `tools/make_structure.py`.
* Nada que envie bytes a uma unidade de controlo real muda sem uma nota do que foi observado no hardware (ou com um analisador lógico) e um teste com o simulador ou o nó de substituição.
* Comunique uma vulnerabilidade em privado: [SECURITY.md](SECURITY.md). Perguntas, ideias e relatórios: electrohobby3d@gmail.com ([SUPPORT.md](SUPPORT.md)).

## 👤 AUTOR

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📜 LICENÇA

Software: GPL-3.0-or-later. Ver [LICENSE](LICENSE). Os projetos de hardware da suite usam a CERN OHL-S.
