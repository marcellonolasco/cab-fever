#!/bin/bash
# Compila o Cab Fever no seu Mac e abre o instalador. Uso: bash build-mac.command
set -e
cd "$(dirname "$0")"
fim() { echo; read -n 1 -s -r -p "Pressione qualquer tecla para fechar." || true; echo; }
trap 'echo; echo "Algo falhou. Copie o texto acima e envie para o Claude."; fim' ERR

if ! xcode-select -p >/dev/null 2>&1; then
  echo "Faltam as ferramentas da Apple. Aceite a instalação na janela que abriu e rode este arquivo outra vez."
  xcode-select --install || true
  trap - ERR; fim; exit 1
fi

if ! command -v cmake >/dev/null 2>&1; then
  if [ ! -x .tools/bin/cmake ]; then
    echo "Baixando o CMake para dentro desta pasta..."
    python3 -m venv .tools
    .tools/bin/pip install -q cmake
  fi
  export PATH="$PWD/.tools/bin:$PATH"
fi

echo "Compilando para Intel e Apple Silicon. Na primeira vez também baixa o JUCE e o motor do NAM."
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel "$(sysctl -n hw.ncpu)" --target CabFever_VST3 CabFever_AU CabFever_Standalone

bash Installer/mac/make-pkg.sh build/CabFever_artefacts/Release "$PWD/Cab-Fever-macOS.pkg"
open Cab-Fever-macOS.pkg
fim
