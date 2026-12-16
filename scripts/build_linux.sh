#!/usr/bin/env bash
# Linux port of build_daemon.ps1 + build_app.ps1
# usage: build_linux.sh <project_dir>
set -euo pipefail
PROJECT="$(realpath "$1")"
TC=/tmp/oo/OpenOrbis/PS4Toolchain
export OO_PS4_TOOLCHAIN=$TC
export DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1
export LD_LIBRARY_PATH=/tmp/ssl11/x/usr/lib/x86_64-linux-gnu
APP="$PROJECT/app"; D="$PROJECT/daemon"
mkdir -p "$D/obj" "$PROJECT/bin" "$APP/obj" "$APP/bin" "$APP/assets/payload"
python3 -I "$PROJECT/scripts/generate_version.py"

CF=(--target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -fno-delete-null-pointer-checks -c -Wall
    -isysroot "$TC" -isystem "$TC/include" -isystem "$TC/include/orbis/_types"
    -I"$D/include" -I"$PROJECT/include" -D__PS4__ -D__ORBIS__)
objs=()
for n in daemon_syscalls main vpad usb_driver config log controller_detect translator generic_hid bt_driver; do
  clang "${CF[@]}" -o "$D/obj/$n.o" "$D/src/$n.c" 2> >(grep -v warning >&2 || true)
  objs+=("$D/obj/$n.o")
done
ld.lld -m elf_x86_64 -pie --script "$TC/link.x" --eh-frame-hdr -L"$TC/lib" -o "$PROJECT/bin/onefamily.elf" "${objs[@]}" -lc -lkernel
cp "$PROJECT/bin/onefamily.elf" "$PROJECT/bin/onefamily.bin"
[ -n "${KEEP_PAYLOAD:-}" ] || cp "$PROJECT/bin/onefamily.bin" "$APP/assets/payload/onefamily.bin"

(cd "$APP" && python3 -I make_sfo_app.py)

CX=(--target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -fno-exceptions -fno-rtti -c -Wall -O2 -DGRAPHICS_USES_FONT
    -isysroot "$TC" -isystem "$TC/include" -isystem "$TC/include/c++/v1"
    -I"$APP/src" -I"$APP/src/common" -I"$PROJECT/include")
aobjs=()
for s in main config_manager installer hid_profile pkg_updater ps_background ui lang; do
  [ -f "$APP/src/$s.cpp" ] || continue
  clang++ "${CX[@]}" -o "$APP/obj/$s.o" "$APP/src/$s.cpp"; aobjs+=("$APP/obj/$s.o")
done
for s in canvas theme pad_art remap_ini app2; do
  clang++ "${CX[@]}" -o "$APP/obj/v2_$s.o" "$APP/src/v2/$s.cpp"; aobjs+=("$APP/obj/v2_$s.o")
done
for s in graphics controller png; do
  clang++ "${CX[@]}" -o "$APP/obj/$s.o" "$APP/src/common/$s.cpp"; aobjs+=("$APP/obj/$s.o")
done
ld.lld -m elf_x86_64 -pie --script "$TC/link.x" --eh-frame-hdr -L"$TC/lib" "$TC/lib/crt1.o" "${aobjs[@]}" -o "$APP/bin/app.elf" \
  -lc -lkernel -lc++ -lSceVideoOut -lSceSysmodule -lSceFreeType -lScePad -lSceUserService -lSceSystemService -lSceNet -lSceNetCtl -lSceSsl -lSceHttp
"$TC/bin/linux/create-fself" -in "$APP/bin/app.elf" -out "$APP/bin/app.oelf" -eboot "$APP/eboot.bin" -paid 0x3800000000000011
(cd "$APP" && "$TC/bin/linux/PkgTool.Core" pkg_build pkg.gp4 . && "$TC/bin/linux/PkgTool.Core" pkg_validate "$(ls *.pkg | head -1)" || true)
ls -la "$APP"/*.pkg
