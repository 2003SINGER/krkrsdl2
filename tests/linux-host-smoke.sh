#!/usr/bin/env bash
# Exercise a local build with generated TJS only. Each probe is a new process.
set -euo pipefail
native=$(realpath "${1:?Pass the native krkrsdl2 executable}")
targets=(native)
if [[ $# -gt 1 ]]; then
    arm=$(realpath "$2")
    targets+=(arm)
fi
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
export HOME="$work/home" XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data"
export SDL_AUDIODRIVER=dummy SDL_RENDER_DRIVER=software
mkdir -p "$HOME" "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$work/MixedCase"
cd "$work/MixedCase"

probe() {
    local arch=$1 step=$2 rc=0
    local cmd=("$native")
    if [[ $arch == arm ]]; then
        cmd=(env SDL_VIDEODRIVER=dummy qemu-aarch64 -L "${ARM_SYSROOT:-/usr/aarch64-linux-gnu}" "$arm")
    fi
    cat > startup.tjs
    timeout -k 2 30 "${cmd[@]}" "$PWD" >"$work/probe.log" 2>&1 || rc=$?
    if [[ $rc != 41 ]]; then
        echo "$arch $step returned $rc, expected 41" >&2
        tail -25 "$work/probe.log" >&2
        exit 1
    fi
    echo "$arch $step passed"
}

for arch in "${targets[@]}"; do
    probe "$arch" script <<'TJS'
function sum(n) { var s=0; for(var i=1;i<=n;i++) s+=i; return s; }
try { throw "caught"; } catch(e) { if(e!="caught") System.exit(42); }
System.exit(sum(100)==5050 ? 41 : 43);
TJS
    probe "$arch" font <<'TJS'
var f=new Font();
var names=f.getList(0);
if(names.count==0) System.exit(45);
f.face=names[0];
System.exit(f.getTextWidth("ABC")>0 ? 41 : 46);
TJS
    probe "$arch" save <<TJS
var a=[123456,"$arch",[1,4,9]];
a.saveStruct("slot-$arch.bin","b");
System.exit(41);
TJS
    test -s "slot-$arch.bin"
done
for arch in "${targets[@]}"; do
    for writer in "${targets[@]}"; do
        probe "$arch" "read-$writer" <<TJS
var a=new Array();
a.loadStruct("slot-$writer.bin");
System.exit(a.count==3 && a[0]==123456 && a[1]=="$writer" && a[2][2]==9 ? 41 : 44);
TJS
    done
done
