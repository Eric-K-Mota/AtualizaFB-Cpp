# AtualizaFB C++

Porte fiel do atualizador Java (org.soma.util.Comando / ScriptAtualizacao) para C++17.
Executa scripts SQL no Firebird 2.1 chamando o `isql` por linha de comando, exatamente como a versao Java.

## Compilar (Windows, MinGW)

```
g++ -std=c++17 -O2 -static src/*.cpp -o AtualizaFB.exe
```

Ou com CMake:

```
cmake -S . -B build
cmake --build build --config Release
```

## Uso

```
AtualizaFB <arquivo.sql> <usuario> <senha> <caminhoBD> [delay_ms]
```

O `isql.exe` precisa estar no PATH (Windows) ou em `$FB_HOME/bin` (Linux).

## Observacoes

- Comportamentos frageis do Java foram mantidos de proposito (deteccao de terminador por substring, `SET TERM ^ ;` com espaco, `commit()`/`rollback()` sem efeito).
- `main.cpp` NAO e porte do `TesteExecucao` (que nao foi descompilado); e um laco minimo.
