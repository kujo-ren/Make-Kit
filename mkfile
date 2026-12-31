Build() {
    pws: New-Item -ItemType Directory -Force build | Out-Null
    pws: zig cc -O2 -Wall -Wextra src/main.c src/parser.c src/runner.c src/kit.c -Iinclude -o build/mk.exe 
    bash: mkdir -p build
    bash: zig cc -O2 -Wall -Wextra src/main.c src/parser.c src/runner.c src/kit.c -Iinclude -o build/mk
    all: echo Build finished
}
