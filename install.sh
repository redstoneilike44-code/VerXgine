#!/usr/bin/env bash
# Installs VerXgine for the current user, without root:
#   ~/.local/bin/verxgine                                  a launcher that runs the binary built here
#   ~/.local/share/applications/verxgine.desktop           the app launcher entry (can be pinned)
#   ~/.local/share/icons/hicolor/512x512/apps/verxgine.png the icon
# The launcher runs <this folder>/build/verxgine, so a rebuild needs no new install.
# Builds VerXgine first if it has not been built yet.
#
#   ./install.sh               install (or update)
#   ./install.sh --uninstall   remove those three files again
#   ./install.sh --build-dir DIR   use another build folder (default: build)
#   ./install.sh --force       replace a "verxgine" in ~/.local/bin that this script did not make
set -euo pipefail

repo="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
build_dir="$repo/build"
uninstall=0
force=0
while [ $# -gt 0 ]; do
    case "$1" in
        --uninstall) uninstall=1 ;;
        --force) force=1 ;;
        --build-dir) shift; build_dir="$(cd "${1:?--build-dir needs a folder}" 2>/dev/null && pwd -P || echo "$1")" ;;
        -h|--help) sed -n '2,13p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) echo "install.sh: unknown option '$1' (try --help)" >&2; exit 2 ;;
    esac
    shift
done

bin_dir="$HOME/.local/bin"
data_dir="${XDG_DATA_HOME:-$HOME/.local/share}"
launcher="$bin_dir/verxgine"
desktop="$data_dir/applications/verxgine.desktop"
icon="$data_dir/icons/hicolor/512x512/apps/verxgine.png"
marker="# VerXgine launcher, made by install.sh"

refresh_menus() {
    # Let the desktop notice the change now rather than at the next login (all optional, all in $HOME).
    command -v update-desktop-database >/dev/null && update-desktop-database -q "$data_dir/applications" || true
    command -v gtk-update-icon-cache >/dev/null && [ -f "$data_dir/icons/hicolor/index.theme" ] \
        && gtk-update-icon-cache -q -t "$data_dir/icons/hicolor" || true
    command -v kbuildsycoca6 >/dev/null && kbuildsycoca6 >/dev/null 2>&1 || true
}

if [ "$uninstall" = 1 ]; then
    if [ -f "$launcher" ] && ! grep -qF "$marker" "$launcher"; then
        echo "Not removing $launcher: install.sh did not make it." >&2
    else
        rm -f "$launcher"
    fi
    rm -f "$desktop" "$icon"
    refresh_menus
    echo "VerXgine launcher, menu entry and icon removed. The source and build folders are untouched."
    exit 0
fi

binary="$build_dir/verxgine"
if [ ! -x "$binary" ]; then
    echo "Building VerXgine first (in $build_dir)..."
    cmake -S "$repo" -B "$build_dir"
    cmake --build "$build_dir" -j"$(nproc 2>/dev/null || echo 4)" --target verxgine
fi

if [ -e "$launcher" ] && ! grep -qF "$marker" "$launcher" && [ "$force" = 0 ]; then
    echo "$launcher already exists and was not made by install.sh; use --force to replace it." >&2
    exit 1
fi

mkdir -p "$bin_dir" "$(dirname "$desktop")" "$(dirname "$icon")"

# The launcher: a tiny script, so the path to this folder (spaces, quotes and all) is quoted once, here.
{
    echo "#!/usr/bin/env bash"
    echo "$marker; ./install.sh --uninstall removes it."
    printf 'binary=%q\n' "$binary"
    echo 'if [ ! -x "$binary" ]; then'
    echo '    echo "verxgine: $binary is missing. Build it with: cmake --build \"$(dirname "$binary")\"" >&2'
    echo '    exit 1'
    echo 'fi'
    echo 'exec "$binary" "$@"'
} > "$launcher.tmp"
chmod 755 "$launcher.tmp"
mv -f "$launcher.tmp" "$launcher"

install -m 644 "$repo/verxgine_logo.png" "$icon"

# Desktop entry from the template. Exec is quoted (the desktop-entry spec escapes " ` $ \ inside quotes);
# Icon is an absolute path, so it shows even where the user icon folder is not searched.
exec_value="$(printf '%s' "$launcher" | sed -e 's/[\\"`$]/\\&/g' -e 's/^/"/' -e 's/$/"/')"
sed -e "s|@LAUNCHER@|$(printf '%s' "$exec_value" | sed 's/[|&\\]/\\&/g')|" \
    -e "s|@ICON@|$(printf '%s' "$icon" | sed 's/[|&\\]/\\&/g')|" \
    "$repo/resources/verxgine.desktop.in" > "$desktop.tmp"
chmod 644 "$desktop.tmp"
mv -f "$desktop.tmp" "$desktop"
command -v desktop-file-validate >/dev/null && desktop-file-validate "$desktop"

refresh_menus

echo "Installed:"
echo "  $launcher  ->  $binary"
echo "  $desktop"
echo "  $icon"
case ":$PATH:" in
    *":$bin_dir:"*) echo "Run it with: verxgine   (or from the app launcher: VerXgine)" ;;
    *) echo "Note: $bin_dir is not on your PATH; add it to run 'verxgine' from a terminal." ;;
esac
