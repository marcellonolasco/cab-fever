#!/bin/bash
# Junta VST3, AU e app num instalador: make-pkg.sh <pasta Release do build> <arquivo .pkg>
set -euo pipefail
REL="$1"; OUT="$2"; HERE="$(cd "$(dirname "$0")" && pwd)"
NAME="Cab Fever"; ID="com.marcellonolasco.cabfever"
VERSION="$(sed -n 's/^project(CabFever VERSION \([0-9.]*\).*/\1/p' "$HERE/../../CMakeLists.txt")"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT

parte() {  # nome, arquivo de origem, pasta de destino
  local root="$T/$1"
  mkdir -p "$root$3"
  ditto "$2" "$root$3/$(basename "$2")"
  mkdir -p "$root$3/$(basename "$2")/Contents/Resources"
  cp "$HERE/../../LICENSE" "$root$3/$(basename "$2")/Contents/Resources/LICENSE.txt"
  cp "$HERE/../../THIRD-PARTY.txt" "$root$3/$(basename "$2")/Contents/Resources/"
  codesign --force --deep --sign - "$root$3/$(basename "$2")"
  # Sem isto, o instalador pode atualizar outra cópia que encontre no disco em vez de instalar no lugar certo.
  pkgbuild --analyze --root "$root" "$T/$1.plist" >/dev/null
  plutil -replace 0.BundleIsRelocatable -bool NO "$T/$1.plist"
  pkgbuild --root "$root" --component-plist "$T/$1.plist" --identifier "$ID.$1" --version "$VERSION" --install-location / "$T/$1.pkg"
}
parte vst3 "$REL/VST3/$NAME.vst3"       "/Library/Audio/Plug-Ins/VST3"
parte au   "$REL/AU/$NAME.component"    "/Library/Audio/Plug-Ins/Components"
parte app  "$REL/Standalone/$NAME.app"  "/Applications"

ARCHS="$(lipo -archs "$REL/VST3/$NAME.vst3/Contents/MacOS/$NAME" | tr ' ' ',')"
MIN="$(/usr/libexec/PlistBuddy -c 'Print :LSMinimumSystemVersion' "$REL/Standalone/$NAME.app/Contents/Info.plist" 2>/dev/null || echo 10.15)"
cat > "$T/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>$NAME $VERSION</title>
  <readme file="notice.html" mime-type="text/html"/>
  <options customize="always" require-scripts="false" hostArchitectures="$ARCHS"/>
  <volume-check><allowed-os-versions><os-version min="$MIN"/></allowed-os-versions></volume-check>
  <choices-outline><line choice="vst3"/><line choice="au"/><line choice="app"/></choices-outline>
  <choice id="vst3" title="VST3" description="Cubase, Ableton Live, Reaper, Studio One"><pkg-ref id="$ID.vst3"/></choice>
  <choice id="au" title="Audio Unit" description="Logic Pro, GarageBand"><pkg-ref id="$ID.au"/></choice>
  <choice id="app" title="App" description="Runs without a DAW"><pkg-ref id="$ID.app"/></choice>
  <pkg-ref id="$ID.vst3" version="$VERSION">vst3.pkg</pkg-ref>
  <pkg-ref id="$ID.au" version="$VERSION">au.pkg</pkg-ref>
  <pkg-ref id="$ID.app" version="$VERSION">app.pkg</pkg-ref>
</installer-gui-script>
XML
productbuild --distribution "$T/distribution.xml" --package-path "$T" --resources "$HERE" "$OUT"
echo "Instalador pronto: $OUT"
