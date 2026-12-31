Build() {
    pws: New-Item -ItemType Directory -Force build\windows | Out-Null
    pws: New-Item -ItemType Directory -Force build\linux | Out-Null
    pws: zig cc -target x86_64-windows-gnu -O2 -Wall -Wextra src/main.c src/parser.c src/runner.c src/kit.c src/updater.c -Iinclude -o build\windows\mk.exe
    pws: zig cc -target x86_64-linux-musl -O2 -Wall -Wextra src/main.c src/parser.c src/runner.c src/kit.c src/updater.c -Iinclude -o build\linux\mk
    bash: mkdir -p build/windows build/linux
    bash: zig cc -target x86_64-windows-gnu -O2 -Wall -Wextra src/main.c src/parser.c src/runner.c src/kit.c src/updater.c -Iinclude -o build/windows/mk.exe
    bash: zig cc -target x86_64-linux-musl -O2 -Wall -Wextra src/main.c src/parser.c src/runner.c src/kit.c src/updater.c -Iinclude -o build/linux/mk
    all: echo Build finished
}
