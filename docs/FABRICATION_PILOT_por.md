# EH3D-NODE-BUNGARD: piloto de fabrico

[English](FABRICATION_PILOT.md) · [Español](FABRICATION_PILOT_spa.md) · [Deutsch](FABRICATION_PILOT_deu.md) · [Français](FABRICATION_PILOT_fra.md) · [Italiano](FABRICATION_PILOT_ita.md) · [日本語](FABRICATION_PILOT_jpn.md) · [中文](FABRICATION_PILOT_zho.md) · **Português**

> **Nada disto foi experimentado numa placa nem numa máquina. O lote que regressa é simulado.**

Um único projeto `.eh3d` leva este nó das fontes aos resultados de um lote: os ramos `code` (fontes da versão), `firmware` (as imagens compiladas, os seus endereços e os comandos do esptool), `assembly`, `test` (o autoteste e a lista de verificação física) e `product`.

## 1. Criar o pacote

São precisos Python 3.12 ou posterior, git, este repositório com as etiquetas de versão, a pasta de uma versão compilada (`dist/release-0.2.0`) e o programa `eh3d-project` do [EH3D-COMMON](https://github.com/JuanenRac/EH3D-COMMON). O piloto só inclui a placa `s3-eth`. A partir da raiz do repositório:

```powershell
py -3 -I tools\fabrication_pilot.py --project-tool C:\path\eh3d-project.exe --dist dist\release-0.2.0 --out ..\bungard-pilot
```

O guião não compila, não programa e não envia nada. A pasta de saída tem de estar vazia e fora do repositório. Para se uma imagem do pacote não for o ficheiro de `dist/` segundo o seu SHA-256.

| Ficheiro | O que é |
|---|---|
| `pilot.eh3d` | O projeto do proprietário, com os resultados do lote simulado importados |
| `factory.eh3d` | Pacote assinado do perfil `ems`: `firmware`, `assembly`, `test`, `product`; sem fontes |
| `return.eh3d` | O que a fábrica devolve (simulado) |
| `PILOT_REPORT.txt` | SHA-256 das imagens e o que saiu e regressou |
| `keys/` | Chaves de assinatura de teste, sem palavra-passe |

As chaves são de teste, para deitar fora. Nunca use as chaves das versões e elimine a pasta no fim. Uma devolução sem a chave da fábrica é recusada; o guião verifica-o.

## 2. Teste físico (F-1), pendente

É o teste numa placa real. **Não** foi feito. Use apenas o que o pacote contém, num computador sem este repositório:

1. Verificar o pacote: `eh3d-project verify factory.eh3d --require-project-signature --pubkey owner.key.pub`.
2. Extrair o firmware e o plano de testes: `eh3d-project extract-branch factory.eh3d firmware fw` e `eh3d-project extract-branch factory.eh3d test test`.
3. Usar uma placa ESP32-S3-ETH nova sem nada ligado. Seguir `fw/esptool_steps.txt`: procurar a porta, escrever, verificar, premir RESET.
4. Abrir a consola série USB (115200), criar o administrador com o código de configuração e definir o token de acesso. A versão mostrada tem de ser a do pacote.
5. Executar o autoteste apenas de leitura: `python test/selftest.py --host NODE --token TOKEN`.
6. Apenas com a cablagem dos passos de montagem, sem ferramenta e com a paragem de emergência ao alcance: executá-lo com `--active` e seguir `test/HARDWARE_CHECKLIST.md`.
7. Escrever o lote: `lots/<lot>/lot.json`, `units.jsonl` e `issues.jsonl` com o que realmente aconteceu (códigos de operador e posto, nunca nomes), colocá-lo numa cópia do pacote com `fabrication create ... production`, exportá-lo com `--profile return` e a sua própria chave e importá-lo com `import-results`.

## 3. Limites

**Bloqueio conhecido:** com as imagens da versão 0.2.0 o guião para no ramo `firmware`. O `eh3d-project` responde `the file holds a private key`, porque a biblioteca TLS incluída nas imagens contém os textos de cabeçalho PEM (não há nelas nenhuma chave). Enquanto o EH3D-COMMON não os distinguir, não é possível criar um pacote com as imagens reais. O resto do percurso foi executado com imagens inventadas.

As imagens são as da versão indicada, pelo que as alterações posteriores em `main` não vão no pacote. O passo `verify` só demonstra que a flash contém o ficheiro. As assinaturas das imagens vão incluídas, mas programar por cabo não as verifica. A cablagem está em [WIRING_AND_FLASHING_por.md](WIRING_AND_FLASHING_por.md).
