"""[env:native] icin gcc/g++ toolchain'ini PATH'e ekler (proje kapsamli).

Bu makinede sistem geneli bir C++ derleyicisi yok; w64devkit
~/.local/w64devkit/ altina acildi. Global PATH'i kirletmemek icin
sadece native test/build sirasinda ekliyoruz.

Baska bir mingw/gcc PATH'te zaten varsa bu script zararsizdir.
"""
import os

Import("env")  # noqa: F821  (PlatformIO/SCons enjeksiyonu)

_CANDIDATES = [
    os.path.expanduser(os.path.join("~", ".local", "w64devkit", "bin")),
]

for _path in _CANDIDATES:
    if os.path.isdir(_path) and _path not in os.environ.get("PATH", "").split(os.pathsep):
        os.environ["PATH"] = _path + os.pathsep + os.environ.get("PATH", "")
        print("native_toolchain: PATH += %s" % _path)
        break
