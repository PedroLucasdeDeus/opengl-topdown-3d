# opengl-topdown-3d

Jogo top-down em 3D com jogabilidade 2D, em C e OpenGL (pipeline fixo) com GLUT.
Trabalho final de Computação Gráfica (UFPI).

## Compilar e rodar

Os comandos são os mesmos nos três sistemas, na raiz do projeto:

```sh
make        # compila o jogo
make run    # compila e abre
make test   # roda os testes (sem janela)
make clean  # apaga o que foi compilado
```

O `Makefile` detecta o sistema sozinho. O jogo deve ser aberto da raiz do projeto, porque lê
`assets/` e `audio/` por caminho relativo.

### Windows

1. Baixe o [w64devkit](https://github.com/skeeto/w64devkit/releases) e extraia numa pasta
   (ex.: `C:\Users\<voce>\tools\w64devkit`).
2. No PowerShell, na raiz do projeto:
   ```powershell
   $env:Path = "C:\Users\<voce>\tools\w64devkit\bin;$env:Path"; make run
   ```

A freeglut já vem compilada no repositório (`third_party/freeglut`); não precisa instalar nada além
do compilador. Não use o gcc do MSYS2 UCRT64: a freeglut estática não liga com ele.

### Linux

Ubuntu / Debian:
```sh
sudo apt install build-essential freeglut3-dev
make run
```

Fedora:
```sh
sudo dnf install gcc make freeglut-devel
make run
```

### macOS

Só as ferramentas de linha de comando da Apple (trazem `cc`, `make`, OpenGL e GLUT):
```sh
xcode-select --install
make run
```

Não precisa de Homebrew nem de XQuartz: o jogo usa o GLUT do próprio macOS. As duas funções
da freeglut que ele não tem são feitas em `src/platform.h`.

## Verificação automática

O GitHub Actions (`.github/workflows/build.yml`) compila e roda os testes em Linux, macOS e
Windows a cada push e PR.
