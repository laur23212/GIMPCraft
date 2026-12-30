#!/bin/sh
# gimpcraft-flatpak.sh — Makes one .flatpak file from a finished AppImage of GIMPCraft.
#
# usage:   gimpcraft-flatpak.sh <AppImage> <version> <result.flatpak>
# used_by: .github/workflows/linux-flatpak.yml
# rules:   It has the same files as the AppImage, which were tested, so nothing is
#          compiled here. The runtime only gives the graphics drivers and fonts.
#          Settings and models are the ones of the AppImage: they are large.
#          Not for Flathub, which wants to build everything from the source.
# agent:   claude-opus-5-6 | anthropic | 2026-12-30 | flatpak | created
set -eu

ID=io.github.laur23212.GIMPCraft
RUNTIME=25.08
HERE="$(dirname -- "$(readlink -f -- "$0")")"
APPIMAGE="$(readlink -f -- "$1")"
VERSION="$2"
RESULT="$(readlink -m -- "$3")"

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
cd "$work"

chmod +x "$APPIMAGE"
"$APPIMAGE" --appimage-extract > /dev/null

mkdir -p app/files/bin app/files/lib app/files/share/applications \
         app/files/share/metainfo app/var/tmp
mv squashfs-root app/files/lib/gimpcraft

cat > app/metadata <<EOF
[Application]
name=$ID
runtime=org.freedesktop.Platform/x86_64/$RUNTIME
sdk=org.freedesktop.Sdk/x86_64/$RUNTIME
command=gimpcraft
EOF

cat > app/files/bin/gimpcraft <<'EOF'
#!/bin/sh
# The models are where the AppImage has them. The settings are too, see
# libgimpbase/gimpenv.c.
export XDG_DATA_HOME="${HOST_XDG_DATA_HOME:-$HOME/.local/share}"
# They could come from an AppImage that started this
unset APPIMAGE APPDIR ARGV0
exec /app/lib/gimpcraft/AppRun "$@"
EOF
chmod +x app/files/bin/gimpcraft

python3 -I "$HERE/gimpcraft-flatpak-names.py" app/files "$ID" "$VERSION"

flatpak build-finish app \
  --share=ipc --share=network \
  --socket=fallback-x11 --socket=wayland \
  --device=all \
  --filesystem=host \
  --filesystem=xdg-config/GIMP:create \
  --filesystem=xdg-data/GIMPCraft:create \
  --filesystem=xdg-config/gtk-3.0:ro \
  --filesystem=/tmp \
  --filesystem=xdg-run/gvfs --filesystem=xdg-run/gvfsd \
  --unset-env=GTK_MODULES \
  --talk-name='org.gtk.vfs.*' \
  --talk-name=org.freedesktop.FileManager1

flatpak build-export --arch=x86_64 repo app stable
flatpak build-bundle --arch=x86_64 \
  --runtime-repo=https://dl.flathub.org/repo/flathub.flatpakrepo \
  repo "$RESULT" "$ID" stable
ls -l "$RESULT"
