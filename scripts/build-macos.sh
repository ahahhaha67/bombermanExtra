#!/bin/bash
set -e

project="$(cd "$(dirname "$0")/.." && pwd)"
edk2="$(cd "${1:-$HOME/Desktop/edk2}" && pwd)"
llvm="${2:-/opt/local/libexec/llvm-20/bin}"
cache="$project/.edk-build"

case "$project$edk2$llvm" in
  *" "*)
    echo "Use paths without spaces for the EDK II build." >&2
    exit 1
    ;;
esac

for executable in clang lld-link llvm-lib; do
  if [ ! -x "$llvm/$executable" ]; then
    echo "LLVM tool $executable was not found in $llvm." >&2
    exit 1
  fi
done
for executable in nasm python3 ffmpeg; do
  command -v "$executable" >/dev/null || { echo "Install $executable first." >&2; exit 1; }
done

mkdir -p "$project/Conf" "$cache"
if [ ! -f "$cache/BaseTools/BuildEnv" ]; then
  # Copy build tools into the project so the original EDK II checkout is read-only.
  ditto --norsrc --noextattr --noqtn "$edk2/BaseTools" "$cache/BaseTools"
  ln -sfn "$edk2/MdePkg" "$cache/MdePkg"
fi

export WORKSPACE="$project"
export PACKAGES_PATH="$edk2"
export EDK_TOOLS_PATH="$cache/BaseTools"
export CONF_PATH="$project/Conf"
export CLANG_BIN="${llvm%/}/"
export PYTHON_COMMAND=python3
export PYTHONPYCACHEPREFIX="$cache/pycache"
cd "$WORKSPACE"
. "$edk2/edksetup.sh"
export PATH="$EDK_TOOLS_PATH/Source/C/bin:$PATH"
export PYTHONPATH="$EDK_TOOLS_PATH/Source/Python${PYTHONPATH:+:$PYTHONPATH}"
jobs="$(python3 -c 'import os; print(min(os.cpu_count() or 1, 8))')"
make -C "$EDK_TOOLS_PATH/Source/C" -j "$jobs"
python3 "$EDK_TOOLS_PATH/Source/Python/build/build.py" \
  -p BombermanPkg/Bomberman.dsc -a X64 -t CLANGPDB -b RELEASE -n "$jobs"

boot="$project/esp/EFI/BOOT"
mkdir -p "$boot"
cp "$project/Build/Bomberman/RELEASE_CLANGPDB/X64/Bomberman.efi" "$boot/BOOTX64.EFI"
python3 "$project/scripts/pack-audio.py" "$boot/BMAUDIO.BIN"
printf '\nBuilt %s\n' "$boot/BOOTX64.EFI"
