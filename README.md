# AtualizaFB C++

Atualizador automatizado de banco de dados **Firebird 2.1**, escrito em C++17.

Executa scripts `.sql` de atualização na ordem das versões, registra cada um na
tabela `ATUALIZACAO` e **para no primeiro erro**.

Porte do projeto Java `org.soma.util.Comando` / `ScriptAtualizacao`, com o
controle de versão acrescentado depois.

---

## Requisitos

- **Compilador C++17**: MinGW-w64 (g++) ou MSVC.
- **Firebird 2.1** instalado, com o `isql` — o `isql.exe` precisa estar no
  `PATH` do Windows (ou a pasta `bin` inteira, para a `fbclient.dll`).
- Windows (o código também compila em Linux, usando `$FB_HOME/bin/isql`).

## Compilando

```powershell
g++ -std=c++17 -O2 -static src/*.cpp -o AtualizaFB.exe
```

Ou com CMake:

```powershell
cmake -S . -B build
cmake --build build --config Release
```

O `CMakeLists.txt` precisa listar todos os fontes:

```cmake
add_executable(AtualizaFB
    src/main.cpp
    src/Comando.cpp
    src/ScriptAtualizacao.cpp
    src/Versao.cpp
)
```

## Uso

Há dois modos de chamada:

```powershell
# 1) Varre a pasta "scripts" ao lado do AtualizaFB.exe
AtualizaFB.exe <nomeUsuario> <senhaSYSDBA> <caminhoBD> [codUsuario] [delay_ms]

# 2) Executa um arquivo especifico
AtualizaFB.exe <arquivo.sql> <nomeUsuario> <senhaSYSDBA> <caminhoBD> [codUsuario] [delay_ms]
```

Exemplo:

```powershell
AtualizaFB.exe "Eric Mota" masterkey "C:\bancos\SOMARETAGUARDA.FDB" 1 600
```

## As duas credenciais — ponto importante

São duas coisas diferentes, e o programa as separa:

| Papel | Quem | Para que |
|---|---|---|
| **Execução** | `SYSDBA` (fixo no código) | Aplica os scripts no banco |
| **Rastreamento** | `<nomeUsuario>` (parâmetro) | Vai para `ATUALIZACAO.NOMEUSUARIO` |

O nome que você informa **não** é usado para conectar — ele só aparece no
registro, para auditoria de quem pediu a atualização. A senha informada é a do
`SYSDBA`.

## Como funciona

1. Lê a pasta `scripts/` (ao lado do executável) ou o arquivo indicado.
2. Extrai a versão do nome de cada arquivo, no formato
   `atualizacao_<anterior>-<nova>[_N].sql` — a versão é o trecho entre o último
   `-` e o `.sql`.
3. Consulta o que já está registrado em `ATUALIZACAO`.
4. Aplica apenas os scripts cuja versão ainda **não** está registrada, em ordem.
5. Grava uma linha em `ATUALIZACAO` para cada arquivo aplicado, **com o sufixo**
   (`2026.02.04.05_2`, por exemplo).
6. Para no primeiro erro e **não registra** a versão que falhou.

### Comparação de versões

A comparação é **numérica, campo a campo**, com o sufixo `_N` tratado
separadamente. Comparar como texto daria errado: `2025.10.27.03` contra
`2025.10.27.00_1` devolveria o inverso do correto, porque `_` vem depois dos
dígitos na tabela ASCII.

### Checagens antes de aplicar

O programa monta a lista de pendentes, imprime tudo e mostra os avisos de
sequência **de uma vez**, antes de tocar no banco:

- **Buraco de sufixo** — dentro de um grupo (mesma versão nova), falta um `_N`:
  existe o `_4` e não existe o `_3`. Quase sempre é arquivo que não foi copiado
  para a pasta.
- **Sequência quebrada** — o `anterior` de um script não casa com a versão que
  vem antes dele.

Em ambos os casos o programa pergunta:

```
  [T] Sim para todos
  [U] Confirmar um por um
  [N] Cancelar
```

Nada é aplicado enquanto você não responder.

## Como o `isql` é chamado

Cada bloco de script é gravado em `C:\temp\sqltemp.sql` e executado por:

```
isql.exe -b -m -i "C:\temp\sqltemp.sql" -user SYSDBA -password <senha> <caminhoBD>
```

O `-b` (*bail on error*) é o que faz o `isql` parar no primeiro erro e devolver
código de retorno diferente de zero — é assim que o programa detecta a falha.
Sem ele, o `isql` segue aplicando o resto do script como se nada tivesse
acontecido.

O divisor de scripts cuida do `SET TERM` nas três formas em que ele aparece nos
scripts da empresa — `SET TERM ^ ;`, `SET TERM ^;` e `SET TERM^;` — e repõe a
linha no topo de cada bloco, porque o `isql` precisa saber do terminador antes
de receber o `^` que fecha o bloco.

## Códigos de saída

Úteis para chamar o programa por tarefa agendada ou script de chamada:

| Código | Significado |
|---|---|
| `0` | Tudo certo |
| `1` | Erro de configuração, pasta ou arquivo não encontrado |
| `2` | Cancelado pelo usuário (avisos recusados) |
| `3` | Erro ao aplicar um script, ou falha ao registrar na `ATUALIZACAO` |

## A tabela ATUALIZACAO

Estrutura usada:

| Coluna | Conteúdo |
|---|---|
| `CODATUALIZACAO` | Chave, gerada pelo banco |
| `DATAULTIMAATUALIZACAO` | Data da aplicação |
| `CODUSUARIO` | Código de quem pediu |
| `NOMEUSUARIO` | Nome de quem pediu |
| `VERSAO` | Versão extraída do nome do arquivo, com o sufixo |

O programa **não altera** essa estrutura — usa apenas as colunas existentes.

## Avisos importantes

- **Faça backup antes de atualizar.** O programa executa cada bloco de script em
  uma sessão própria do `isql`, que confirma na hora. Se um script falhar no meio,
  os comandos anteriores ficam aplicados: ao rodar de novo, ele recomeça do início
  e pode parar em "objeto já existe".
- **Não deixe o IBExpert (ou outra ferramenta) conectado ao banco durante a
  atualização.** Uma sessão com transação aberta pode segurar metadado e causar
  deadlock (`SQLSTATE = 40001`) nos comandos de `ALTER TABLE`.
- A senha vai por argumento de linha de comando, então ela aparece no histórico
  do PowerShell e na lista de processos enquanto o programa roda.

## Estrutura do projeto

```
src/
  main.cpp                  ponto de entrada, varredura da pasta, laço de aplicação
  Comando.h/.cpp            executa SQL pelo isql; lê resultado de consulta
  ScriptAtualizacao.h/.cpp  carrega o .sql, divide em blocos, trata o SET TERM
  Versao.h/.cpp             leitura e comparação das versões do nome do arquivo
  Util.h                    funções que imitam trim, split e os.name do Java
CMakeLists.txt
```

## Histórico

Porte do projeto Java original (`Comando` e `ScriptAtualizacao`), que executava
os scripts pelo `isql` e registrava a data na `ATUALIZACAO`. A versão em C++
acrescentou o controle de versão: passou a consultar o que já foi aplicado, a
aplicar só os pendentes em ordem e a registrar cada arquivo com a sua versão.
