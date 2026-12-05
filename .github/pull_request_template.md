## Resumo
<!-- Em 2 ou 3 frases: o que este PR entrega e por que ele existe. -->

## O que mudou
<!-- Um item por arquivo ou grupo de arquivos, dizendo o que mudou em cada um. -->
- `src/arquivo.c`:

## Decisões de código
<!-- Por que foi feito desse jeito e não de outro. Cada um precisa defender isso na apresentação. -->
-

## Como testar
<!-- Comandos exatos e o resultado esperado. -->
```powershell
$env:Path = "C:\Users\<usuario>\tools\w64devkit\bin;$env:Path"; make test
```
Resultado esperado:

## Fora do escopo / pendências
<!-- O que ficou de fora de propósito e o que ainda precisa ser feito. -->
-

## Checklist
- [ ] A branch de destino é a `main`
- [ ] `make test` passa
- [ ] O jogo abre (`make run`) e o que mudou foi visto funcionando
- [ ] `CLAUDE.md` atualizado se houve decisão nova
