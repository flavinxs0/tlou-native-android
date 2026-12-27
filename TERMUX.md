# Teste direto no Termux

Dentro do diretório do projeto:

```sh
pkg update
pkg install -y clang cmake
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j1
ctest --test-dir build --output-on-failure
```

O teste cria e remove um arquivo temporário pequeno. Não abre EBOOT, ISO ou dados do jogo. Compile dentro do diretório privado do Termux, não em armazenamento compartilhado.
