#!/bin/bash
# Casa de Copas Stutter - instalador (Logic AU + VST3)
DIR="$(cd "$(dirname "$0")" && pwd)"
N="Casa de Copas Stutter"
mkdir -p ~/Library/Audio/Plug-Ins/Components ~/Library/Audio/Plug-Ins/VST3
rm -rf ~/Library/Audio/Plug-Ins/Components/"$N.component" ~/Library/Audio/Plug-Ins/VST3/"$N.vst3"
cp -R "$DIR/$N.component" ~/Library/Audio/Plug-Ins/Components/
cp -R "$DIR/$N.vst3" ~/Library/Audio/Plug-Ins/VST3/
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"$N.component" 2>/dev/null
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"$N.vst3" 2>/dev/null
killall -9 AudioComponentRegistrar 2>/dev/null
echo "Casa de Copas Stutter instalado."
echo "Logic: Audio FX > Audio Units > Casa de Copas > Casa de Copas Stutter"
echo "Ableton: Plug-ins > VST3 > Casa de Copas (activa VST3 en Preferencias > Plug-ins y Rescan si no aparece)"
