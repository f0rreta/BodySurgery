#!/bin/sh
# Compila com o Zig (pip install -r requirements.txt). Em Windows: python -m ziglang c++ com os mesmos argumentos.
set -e
cd "$(dirname "$0")"
mkdir -p dist/plugins
INC="$(python3 -c "import ziglang,os;print(os.path.dirname(ziglang.__file__))")/lib/libc/include/any-windows-any"
python3 -m ziglang c++ -target x86_64-windows-gnu -mcpu=x86_64 -std=c++20 -O2 -s -shared -nostdlib \
  -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-sanitize=all -fno-stack-protector -fno-builtin -fno-math-errno -fms-extensions -Wall -Wextra \
  -Isdk -isystem "$INC" src/BodySurgery.cpp -lkernel32 -Wl,-e,DllMain -o dist/plugins/BodySurgery.asi
rm -f dist/plugins/*.lib dist/plugins/*.pdb
