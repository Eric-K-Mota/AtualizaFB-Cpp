// main.cpp - ponto de entrada MINIMO.
// O TesteExecucao (classe Java que usava estas classes) nao foi descompilado,
// entao este laco NAO e um porte dele.
//
// Uso: AtualizaFB <arquivo.sql> <usuario> <senha> <caminhoBD> [delay_ms]
#include "ScriptAtualizacao.h"

#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    if (argc < 5) {
        std::cerr << "Uso: " << argv[0] << " <arquivo.sql> <usuario> <senha> <caminhoBD> [delay_ms]" << std::endl;
        return 1;
    }
    const int delay = argc > 5 ? std::stoi(argv[5]) : 500;
    ScriptAtualizacao script(argv[1], argv[2], argv[3], argv[4], delay);
    if (!script.carregado()) return 1;

    int executados = 0;
    while (auto cmd = script.buscaProximoComando()) {
        if (cmd->getCodigoSql().empty()) continue;  // SET TERM
        const int ret = cmd->executa();
        if (ret != 0) {
            std::cout << "\nERRO no comando iniciado na linha " << (cmd->getLinha() + 1) << " (codigo " << ret << ")\n"
                      << "Comando:\n" << cmd->getCodigoSql() << "\nMensagem:\n" << cmd->getMsgRetorno()
                      << "\n\nScript pendente:\n" << script.scriptPendente() << std::endl;
            return 3;
        }
        script.adicionaComandoExecutado(*cmd);
        ++executados;
    }
    std::cout << "Atualizacao concluida. Comandos executados: " << executados << std::endl;
    return 0;
}
