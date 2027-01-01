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

## Licenças

- JUCE 9: AGPLv3 ou licença comercial da JUCE. Para distribuir o plugin com código fechado, veja https://juce.com/get-juce
- NeuralAmpModelerCore: MIT. Eigen: MPL 2.0. nlohmann/json: MIT. Fonte Inter: SIL OFL 1.1 (`Assets/Inter-LICENSE.txt`).
