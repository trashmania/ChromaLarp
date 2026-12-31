#!/usr/bin/env bash
# ChromaLarp — установщик/сборка для Arch Linux.
# Использование:
#   ./install-arch.sh
#   CHROMALARP_PREFIX="$HOME/.local" ./install-arch.sh
#   CHROMALARP_BRANCH=linux ./install-arch.sh
set -euo pipefail

REPO_URL="${CHROMALARP_REPO_URL:-https://github.com/trashmania/ChromaLarp.git}"
BRANCH="${CHROMALARP_BRANCH:-linux}"
PREFIX="${CHROMALARP_PREFIX:-/usr/local}"
BUILD_DIR="${CHROMALARP_BUILD_DIR:-}"
JOBS="${CHROMALARP_JOBS:-$(nproc 2>/dev/null || echo 4)}"

if ! command -v pacman >/dev/null 2>&1; then
    echo "Этот скрипт предназначен для Arch Linux (нужен pacman)." >&2
    exit 1
fi

if [[ ${EUID} -eq 0 ]]; then
    SUDO=""
else
    SUDO="sudo"
fi

DEPS=(
    base-devel git cmake ninja extra-cmake-modules
    qt6-base qt6-networkauth qt6-svg qt6-imageformats qt6-translations
    cmark libarchive tomlplusplus qrencode zlib libpng libxml2
)

missing=()
for pkg in "${DEPS[@]}"; do
    if ! pacman -Qq "$pkg" >/dev/null 2>&1; then
        missing+=("$pkg")
    fi
done

if [[ ${#missing[@]} -gt 0 ]]; then
    echo "==> Устанавливаю недостающие зависимости: ${missing[*]}"
    # shellcheck disable=SC2086
    $SUDO pacman -S --needed --noconfirm "${missing[@]}"
fi

CLEANUP=()
cleanup() {
    for d in "${CLEANUP[@]}"; do
        [[ -n "$d" && -d "$d" ]] && rm -rf "$d"
    done
}
trap cleanup EXIT

if [[ -f "./CMakeLists.txt" && -f "./launcher/ui/pages/instance/ModFolderPage.cpp" ]]; then
    SRC_DIR="$PWD"
    echo "==> Использую локальную копию исходников: $SRC_DIR"
else
    SRC_DIR="$(mktemp -d)"
    CLEANUP+=("$SRC_DIR")
    echo "==> Клонирую $REPO_URL (ветка $BRANCH)"
    git clone --depth 1 --branch "$BRANCH" "$REPO_URL" "$SRC_DIR/ChromaLarp"
    SRC_DIR="$SRC_DIR/ChromaLarp"
fi

if [[ -z "$BUILD_DIR" ]]; then
    BUILD_DIR="$(mktemp -d)"
    CLEANUP+=("$BUILD_DIR")
fi
mkdir -p "$BUILD_DIR"

# Установка в /usr/local требует sudo; установка в $HOME/.local или /tmp — нет.
if [[ -d "$PREFIX" ]]; then
    if [[ -w "$PREFIX" ]]; then INSTALL_SUDO=""; else INSTALL_SUDO="$SUDO"; fi
else
    PREFIX_PARENT="$(dirname "$PREFIX")"
    if [[ -w "$PREFIX_PARENT" ]]; then INSTALL_SUDO=""; else INSTALL_SUDO="$SUDO"; fi
fi

echo "==> Конфигурирую сборку (Release)"
cmake -S "$SRC_DIR" -B "$BUILD_DIR" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$PREFIX" \
    -DLauncher_BUILD_PLATFORM=archlinux \
    -DLauncher_ENABLE_JAVA_DOWNLOADER=OFF

echo "==> Собираю ($JOBS потоков)"
cmake --build "$BUILD_DIR" -j "$JOBS"

echo "==> Тесты"
ctest --test-dir "$BUILD_DIR" --output-on-failure -j "$JOBS" || echo "Предупреждение: часть тестов не прошла"

echo "==> Устанавливаю в $PREFIX"
$INSTALL_SUDO cmake --install "$BUILD_DIR" --prefix "$PREFIX"

echo
echo "Готово! ChromaLarp установлен."
echo "Запуск: chromalarp (или через меню приложений)."
echo "Помни: это очень плохая штука — лучше не скачивать :3"
