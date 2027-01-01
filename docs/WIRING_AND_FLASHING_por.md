# EH3D-NODE-BUNGARD: guia de cablagem e gravação

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · [Français](WIRING_AND_FLASHING_fra.md) · [Italiano](WIRING_AND_FLASHING_ita.md) · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · **Português**

[Manual do utilizador](USER_MANUAL_por.md)

> **Nada do que aqui se descreve foi experimentado numa placa, num módulo ou numa máquina.** Tudo vem do código-fonte, das suas definições e dos ficheiros publicados. Confirme cada pino com o esquema da sua placa e com um multímetro, retire a ferramenta e mantenha uma mão no interruptor geral. Nada disto é um sistema de segurança.

*Tradução sem revisão de um falante nativo; a página em inglês é a referência.*

Este nó ocupa o lugar do PC na porta RS-232 da unidade de controlo de uma máquina Bungard CCD. Cablagem completa: [WIRING.md](WIRING.md).

## 1. O que é preciso

- Uma placa ESP32-S3: **s3-eth** (Waveshare ESP32-S3-ETH, W5500, cabo) ou **s3-wifi** (ESP32-S3-WROOM-1 N16R8, só Wi-Fi). 16 MB de flash e PSRAM octal. Cada imagem é para uma só placa.
- Um cabo USB de dados e um computador com Python.
- Um conversor RS-232 MAX3232 alimentado a 3,3 V e um cabo DB9 direto (não null-modem).
- Para as lâmpadas cinco transístores NPN; para o fuso um conversor de PWM para 0-10 V e dois relés ou optoacopladores.

## 2. Placa e alimentação

Alimente a placa por USB-C ou pelo pino de 5 V; a placa Ethernet também aceita PoE se tiver o módulo PoE. Nunca PoE e 5 V ao mesmo tempo.

No código existe um perfil `p4-eth` (ESP32-P4); é experimental e não se publica nenhuma imagem. A placa de suporte de [BOARD.md](BOARD.md) é um projeto em papel.

## 3. Cablagem: entradas e saídas

O nó é a ponta DTE do cabo. **Um pino do ESP32 é de 3,3 V e o RS-232 ronda ±12 V: nunca os ligue diretamente.** Estes são os pinos de fábrica das placas S3; todos se alteram no painel (página Máquina).

| Pino DB9 | Sinal | GPIO | Através do MAX3232 |
|---|---|---|---|
| 3 | TXD | 17 | T1IN → T1OUT |
| 4 | DTR | 15 | T2IN → T2OUT |
| 1 | DCD | 16 | R1OUT ← R1IN |
| 9 | RI | 21 | R2OUT ← R2IN |
| 5 | GND | GND | GND |

| Sinal | GPIO | Sentido |
|---|---|---|
| HOME X / HOME Y / HOME Z | 1 / 2 / 7 | entrada |
| ENABLE / TOOL | 8 / 38 | entrada |
| PWM de velocidade do fuso | 4 | saída |
| FWD / REV | 5 / 6 | saída |

- Os pinos 7 e 8 do DB9 estão unidos dentro da unidade de controlo; o 2 e o 6 não se usam.
- Lâmpadas: ânodo da lâmpada → 10 kΩ → base de um NPN, emissor à massa, coletor ao pino. Uma lâmpada acesa põe o pino em nível baixo. Não ponha o LED de um optoacoplador diretamente sobre uma lâmpada.
- Fuso: PWM (2000 Hz) para o conversor 0-10 V e a sua saída para VI e ACM do variador. FWD e REV fecham FOR e REV contra DCM por relé ou optoacoplador, nunca diretamente; junte uma resistência de 10 kΩ que mantenha cada um desligado enquanto o chip arranca.
- Una as massas do nó, dos conversores e da máquina. Sem fuso ponha `spindle.max_rpm` a 0.
- Antes do primeiro arranque compare os parâmetros do variador de [WIRING.md](WIRING.md) com o manual dele: uma frequência errada pode danificar o fuso.

## 4. Paragem física

**A entrada de paragem vem desativada de fábrica** (`machine.estop.enabled` desligado e nenhum pino escolhido nas placas S3). Até a ativar, o nó não lê nenhum botão e o autodiagnóstico avisa com `BND-E01` enquanto os pinos da máquina estiverem ativos. Para a usar:

1. Ligue um contacto **normalmente fechado (NC)** entre um GPIO livre e a massa, através de um optoacoplador ou de uma entrada protegida.
2. No painel, página Máquina, ative a paragem de emergência, escolha o pino e deixe *ativa em nível baixo* desligada.
3. Guarde e reinicie. Premido ou fio cortado = paragem. Largue o botão e volte a armar no programa.

- Com um contacto normalmente aberto (NO) ative `estop.active_low`; um fio cortado **não** é então detetado.
- Um fio em curto-circuito à massa não é detetado.
- O botão tem também de cortar **por si mesmo** o variador e a unidade de controlo, com um segundo contacto e sem microcontrolador. A entrada do nó nunca é a única paragem.

## 5. Gravação do firmware

Os comandos abaixo usam o ficheiro `s3-eth`. Para a placa Wi-Fi troque `s3-eth` por `s3-wifi`.

Transfira `eh3d-node-bungard-0.2.2-s3-eth-complete.bin` e `eh3d-node-bungard-0.2.2-s3-eth-complete.bin.sha256` para a mesma pasta a partir da [última release](https://github.com/JuanenRac/EH3D-NODE-BUNGARD/releases/latest) (0.2.2 à data da escrita; use os nomes mais recentes).

Verifique a transferência no PowerShell. Os dois valores têm de ser iguais; caso contrário não use o ficheiro.

```powershell
(Get-FileHash .\eh3d-node-bungard-0.2.2-s3-eth-complete.bin -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-bungard-0.2.2-s3-eth-complete.bin.sha256
```

Instale o esptool, ligue a placa com um cabo USB de dados e procure a porta no Gestor de Dispositivos (`COM5` é um exemplo). Se a porta não aparecer, mantenha BOOT, prima RESET e largue BOOT. `flash_id` deve responder antes de gravar.

```powershell
py -m pip install esptool
py -m esptool --chip esp32s3 -p COM5 flash_id
py -m esptool --chip esp32s3 -p COM5 write_flash 0x0 eh3d-node-bungard-0.2.2-s3-eth-complete.bin
```

O ficheiro `-complete.bin` é gravado no endereço `0x0` e **apaga as definições e utilizadores guardados**. O `-app.bin` serve apenas a página Firmware do painel, com o nó já a funcionar.

Os ficheiros `.sig` são as assinaturas que o firmware verifica nas suas próprias atualizações; a gravação por cabo não as verifica, por isso confirme o SHA-256.

### Imagens sem marca de placa e recuperação por cabo

A partir da versão a seguir à 0.2.0, o nó recusa qualquer imagem de firmware que não indique a sua placa (`wrong_firmware`): um ficheiro enviado a partir do painel, uma versão do GitHub, uma imagem enviada pelo EH3D-SERVER e o arranque da outra partição. **As imagens já publicadas (até à 0.2.0) não têm marca e são recusadas**, pelo que um nó com o firmware novo não pode voltar a elas a partir do painel. Um nó com um firmware anterior atualiza-se para o novo como habitualmente.

Para repor uma imagem antiga, ou recuperar um nó que não pode ser atualizado pela rede, use o cabo: grave o `-complete.bin` da sua placa com os comandos acima (`write_flash 0x0`). O cabo não verifica a marca. Substitui as definições e os utilizadores guardados, por isso exporte antes as definições se o nó ainda responder. Não experimentado numa placa.

## 6. Primeiro arranque

O registo e o código de instalação saem pela **porta USB nativa** do chip (GPIO 19/20), a 115200 baud, em qualquer monitor série. Numa placa com duas tomas USB use a nativa, não a da ponte USB-série.

1. Abra o monitor série e reinicie a placa. Enquanto não houver utilizador, o código é escrito a cada 15 segundos.
2. Ligue-se à rede Wi-Fi `EH3D-SETUP-xxxxxx`; a palavra-passe é esse código.
3. Abra `http://192.168.4.1/`, introduza o código e crie o administrador.
4. Escolha o acesso (cabo ou a Wi-Fi a usar) e o nome do nó.
5. Na página Máquina defina o token de acesso da ligação de controlo (8 a 64 caracteres imprimíveis). Sem ele o nó recusa ser controlado.

Manter BOOT 8 segundos nos primeiros 30 segundos após ligar apaga definições e utilizadores.

## 7. Como verificar

- O registo série mostra `EH3D-NODE-BUNGARD` e a versão; a página Firmware mostra a mesma.
- Antes de ligar a máquina: no DB9, TXD em repouso tem de ser negativo.
- Página Estado: as lâmpadas HOME mudam quando os eixos estão nos fins de curso.
- Com a paragem ativa: prima o botão e depois solte um dos fios; ambos têm de mostrar paragem e a armação tem de ser recusada.
- Autoteste só de leitura a partir de um computador, numa cópia do repositório:

```powershell
python tools/selftest.py --host NODE --token TOKEN --user admin --password PASS
```

Com `--active` o fuso roda e as paragens são cronometradas: só sem ferramenta. Siga [HARDWARE_CHECKLIST.md](HARDWARE_CHECKLIST.md); se um passo de paragem falhar, não execute trabalhos.

## 8. O que não se sabe

- O pinout completo da unidade de controlo em eurocard e da sua placa de interface, além dos sinais do DB9 e dos ânodos das lâmpadas indicados.
- As tramas RS-485 do variador Huanyang HY02D223B: escritas a partir de descrições públicas e não confirmadas. Mantenha `spindle.drive = analog`.
- Se esses pinos estão livres no conector da sua placa e quanto pode dar a fonte de 5 V da caixa.
