cmake_minimum_required(VERSION 3.10)
project(AtualizaFB CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(AtualizaFB
    src/main.cpp
    src/Comando.cpp
    src/ScriptAtualizacao.cpp
    src/Versao.cpp
)

if(MINGW)
    target_link_options(AtualizaFB PRIVATE -static)
endif()
