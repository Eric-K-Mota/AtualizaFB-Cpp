// main.cpp - ponto de entrada.
// Uso: AtualizaFB <arquivo.sql> <nomeUsuario> <senhaSYSDBA> <caminhoBD> [codUsuario] [delay_ms]
#include "ScriptAtualizacao.h"
#include "Util.h"

#include <algorithm>
#include <iostream>
#include <string>

// Extrai a versao do nome do arquivo, no formato
// atualizacao_<anterior>-<nova>.sql  ou  atualizacao_<anterior>-<nova>_N.sql
std::string versaoDoNomeArquivo(const std::string& caminho) {
    const auto barraWin = caminho.find_last_of('\\');
    const auto barraNix = caminho.find_last_of('/');
    const auto barra = std::max(barraWin, barraNix);
    std::string nome = (barra == std::string::npos) ? caminho : caminho.substr(barra + 1);

    const std::string baixo = util::paraMaiusculas(nome);
    const auto posSql = baixo.rfind(".SQL");
    if (posSql != std::string::npos) nome = nome.substr(0, posSql);

    const auto posTraco = nome.rfind('-');
    if (posTraco == std::string::npos) return "";
    return nome.substr(posTraco + 1);
}

int main(int argc, char* argv[]) {
    if (argc < 5) {
        std::cerr << "Uso: " << argv[0]
                  << " <arquivo.sql> <nomeUsuario> <senhaSYSDBA> <caminhoBD> "
                     "[codUsuario] [delay_ms]\n";
        return 1;
    }

    Credenciais cred;
    cred.nomeUsuario   = argv[2];
    cred.execucaoSenha = argv[3];
    cred.caminhoBD     = argv[4];
    cred.codUsuario    = argc > 5 ? argv[5] : "0";
    const int delay    = argc > 6 ? std::stoi(argv[6]) : 500;
    const std::string versao = versaoDoNomeArquivo(argv[1]);

    std::cout << "Banco: " << cred.caminhoBD << std::endl;
    std::cout << "Executando como: " << cred.execucaoUsuario << std::endl;
    std::cout << "Rastreando como: " << cred.nomeUsuario << std::endl;
    std::cout << "Versao: " << versao << std::endl;

    ScriptAtualizacao script(argv[1], cred, delay);
    if (!script.carregado()) return 1;

    int executados = 0;
    while (auto cmd = script.buscaProximoComando()) {
        // Descarta apenas o bloco que nao tem SQL nenhum; no repasse fiel todo
        // bloco comeca com SET TERM, entao nao se pode filtrar pelo inicio.
        const std::string sqlMaius = util::paraMaiusculas(cmd->getCodigoSql());
        const bool temSql =
            sqlMaius.find("CREATE")  != std::string::npos ||
            sqlMaius.find("ALTER")   != std::string::npos ||
            sqlMaius.find("INSERT")  != std::string::npos ||
            sqlMaius.find("UPDATE")  != std::string::npos ||
            sqlMaius.find("DELETE")  != std::string::npos ||
            sqlMaius.find("SELECT")  != std::string::npos ||
            sqlMaius.find("EXECUTE") != std::string::npos ||
            sqlMaius.find("COMMIT")  != std::string::npos;
        if (!temSql) continue;

        const int ret = cmd->executa();
        if (ret != 0) {
            std::cout << "\nERRO na linha " << (cmd->getLinha() + 1)
                      << " (codigo " << ret << ")\n"
                      << "Comando:\n" << cmd->getCodigoSql() << "\n"
                      << "Mensagem:\n" << cmd->getMsgRetorno() << std::endl;
            return 3;
        }

        std::cout << "  OK (linha " << (cmd->getLinha() + 1) << ", "
                  << cmd->getCodigoSql().size() << " bytes)" << std::endl;
        script.adicionaComandoExecutado(*cmd);
        ++executados;
    }

    std::cout << "Gravando o registro em ATUALIZACAO..." << std::endl;
    script.gravaDataAlteracao(cred.nomeUsuario, std::stoi(cred.codUsuario), versao);

    std::cout << "Concluido. Comandos executados: " << executados << std::endl;
    return 0;
}
