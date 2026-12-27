# TLOU Android Native Foundation

Base experimental em C++17 para pesquisa de infraestrutura de um possível port nativo ARM64/Android de The Last of Us.

## Estado real do projeto

- **Streaming genérico implementado:** leitura aleatória com `pread` e cache LRU limitado em bytes.
- **Testes locais:** cobrem leitura entre blocos, EOF, cache hits, evicções LRU e limite de memória.
- **Experimento Android/Vulkan:** há um código-fonte NativeActivity que tenta criar uma surface Vulkan e enumerar filas gráficas. É apenas um teste de plataforma, não um renderer do PS3.
- **Ainda não existe runtime PS3, parser de mídia do jogo, VFS integrado, tradução PPU/SPU, HLE, renderer RSX/GCM, áudio ou controles do jogo.**
- **Não existe APK jogável de The Last of Us neste repositório.**

O módulo de streaming ainda não está conectado ao código NativeActivity ou a um runtime. O manifesto é um esqueleto de teste; este repositório não contém um pipeline Android/Gradle/NDK completo.

## Estrutura

- `include/tlou/streaming_file.hpp` — API do leitor/cache.
- `src/streaming_file.cpp` — implementação POSIX.
- `tests/streaming_file_test.cpp` — teste automatizado.
- `android-apk/` — manifesto e experimento NativeActivity/Vulkan.
- `android_link_test.cpp` — teste mínimo de link Android.

## Compilar os testes no Termux

No Termux, dentro do diretório do projeto:

```sh
pkg update
pkg install -y clang cmake
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j1
ctest --test-dir build --output-on-failure
```

Ou compile diretamente:

```sh
clang++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -pthread \
  -Iinclude src/streaming_file.cpp tests/streaming_file_test.cpp \
  -o streaming_file_test
./streaming_file_test
```

O teste cria um arquivo temporário pequeno. Não abre nem precisa de ISO, EBOOT, firmware ou arquivos do jogo.

## Limites e próximos marcos

O cache é uma peça genérica e não interpreta a estrutura de arquivos de TLOU. Para avançar será necessário, entre outras etapas, uma entrada de executável utilizável por via autorizada, inventário de módulos, runtime PPU/SPU, serviços HLE, VFS, renderer RSX/GCM sobre Vulkan Android e adaptadores de áudio/entrada. Cada etapa precisa de testes independentes.

O alvo de desenvolvimento considerado é um Moto G35 com 4 GB de RAM, mas não há medições de desempenho do jogo nem garantia de que ele será executável nesse aparelho.

## Dados protegidos

Não adicione a este repositório ISOs, EBOOTs, ELF do jogo, firmware, chaves, RAP/RIF, dumps ou outros arquivos protegidos. Esses dados devem permanecer fora do código-fonte e do APK, e só devem ser usados por meios autorizados.

## Licença

Consulte [LICENSE](LICENSE).