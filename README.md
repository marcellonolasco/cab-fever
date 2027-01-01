# Cab Fever

Leitor de impulse response estéreo e de capturas NAM (A1 e A2), em VST3, AU (Mac) e app.

Mac: macOS 10.15 (Catalina) ou mais novo, Intel e Apple Silicon. Windows: 11, 64 bits.

## Gerar os instaladores

**Mac e Windows, pelo GitHub.** Ponha esta pasta num repositório (a pasta `.github` também; no Finder, Cmd+Shift+ponto
mostra os arquivos ocultos). A aba Actions compila, testa e gera `Cab-Fever-macOS` (.pkg) e `Cab-Fever-Windows` (.exe).

**Só Mac, no seu computador.** No Terminal escreva `bash ` (com espaço), arraste `build-mac.command` e pressione Enter.
No fim, o instalador `Cab-Fever-macOS.pkg` abre sozinho.

## Avisos ao instalar

Os instaladores não têm assinatura paga (Apple Developer ID e certificado de código do Windows), por isso o sistema avisa:
- Mac: depois do aviso, Ajustes do Sistema > Privacidade e Segurança > Abrir Mesmo Assim.
- Windows: Mais informações > Executar assim mesmo.

## Como o som passa

Input > NAM > Mic A + Mic B > HPF, LPF, Low, Mid, High > Room > Cab Level > Output

- Sem IR em uso, o sinal passa pelas caixas sem alteração. Com IR em um lado só, o outro fica mudo.
- IR: .wav, .aif e .flac, mono ou estéreo, até 2 segundos. O volume das IRs é igualado ao carregar.
- Position em 0.50 e Distance em 2 cm não alteram a IR. Fora disso simulam, com filtros e atraso, o microfone noutro ponto.
- Input Stereo usa um NAM para cada lado quando os lados são diferentes (o dobro de CPU). Mono soma os dois lados.
- O NAM só acrescenta latência quando a sessão não está na taxa da captura (quase sempre 48 kHz); a DAW compensa.
- Os projetos e presets guardam o caminho dos arquivos, não uma cópia: se mover uma IR, aparece "Missing".

## Mudar o nome

No começo do `CMakeLists.txt`.

## Licença

Copyright (C) 2027 Marcello Nolasco. Software livre sob a [GNU AGPL versão 3](LICENSE), sem garantia.
Os créditos e as licenças do JUCE, NeuralAmpModelerCore, Eigen, nlohmann/json, Inter e outros estão em
[THIRD-PARTY.txt](THIRD-PARTY.txt). A arte da janela é original, desenhada por `Assets/source/render_background.py`.

Cab Fever não tem ligação com os fabricantes de amplificadores, caixas ou plugins citados em nomes de arquivos IR ou NAM.

## English

Cab Fever is a free stereo impulse response loader with a NAM (A1 and A2) player, as VST3, AU (Mac) and app.
macOS 10.15 or later, Intel and Apple Silicon. Windows 11, 64-bit. The installers are not signed: on a Mac, after the
warning, go to System Settings > Privacy & Security > Open Anyway; on Windows, More info > Run anyway.
To build it, run `build-mac.command` or see `.github/workflows/build.yml`.
