// ScriptAtualizacao.cpp - porte fiel de org.soma.util.ScriptAtualizacao (Java).
#include "ScriptAtualizacao.h"
#include "Util.h"

#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iostream>

ScriptAtualizacao::ScriptAtualizacao(const std::string& nomeArquivo) { carregaArquivo(nomeArquivo); }

ScriptAtualizacao::ScriptAtualizacao(const std::string& nomeArquivo, const std::string& usr,
                                     const std::string& pwd, const std::string& bd)
    : usuario(usr), senha(pwd), caminhoBD(bd) {
    carregaArquivo(nomeArquivo);
}

ScriptAtualizacao::ScriptAtualizacao(const std::string& nomeArquivo, const std::string& usr,
                                     const std::string& pwd, const std::string& bd, int delay)
    : usuario(usr), senha(pwd), caminhoBD(bd), delayComandos(delay) {
    carregaArquivo(nomeArquivo);
}

void ScriptAtualizacao::carregaArquivo(const std::string& nomeArquivo) {
    std::ifstream in(nomeArquivo, std::ios::binary);
    if (!in) {
        std::cerr << "Arquivo nao encontrado: " << nomeArquivo << std::endl;
        return;
    }
    std::cout << "Carregando o arquivo..." << std::endl;
    std::string arquivo, linha;
    while (std::getline(in, linha)) {
        if (!linha.empty() && linha.back() == '\r') linha.pop_back();
        arquivo += linha + "\n";
    }
    script = util::splitJava(arquivo);
    scriptCarregado = true;
}

std::unique_ptr<Comando> ScriptAtualizacao::buscaProximoComando() {
    if (!scriptCarregado) {
        std::cout << "E necessario ler o script antes de buscar os comandos !" << std::endl;
        std::exit(1);
    }

    std::string comando, comandoArquivo;
    if (terminadorAtual != ";") comando += "set term " + terminadorAtual + ";\n";

    const int tamanho = static_cast<int>(script.size());
    if (iPosInicio >= tamanho) return nullptr;

    for (iPosFim = iPosInicio; script[iPosFim].find(terminadorAtual) == std::string::npos; ++iPosFim) {
        comandoArquivo += script[iPosFim] + "\n";
        if (iPosFim + 1 >= tamanho) break;
    }
    comandoArquivo += script[iPosFim] + "\n";  // igual ao Java (repete a ultima linha se nao houver terminador)

    if (terminadorAtual != ";")
        comando += comandoArquivo + "\n set term ;" + terminadorAtual;
    else
        comando = comandoArquivo;

    if (util::trimJava(comandoArquivo).empty()) return nullptr;

    const int iPosInicioComando = iPosInicio;
    iPosAtualArquivo = iPosInicioComando;
    iPosInicio = iPosFim + 1;

    if (util::paraMaiusculas(comandoArquivo).find("SET TERM") != std::string::npos &&
        util::trimJava(comandoArquivo).substr(0, 2) != "--") {
        // Java: novo terminador = caractere antes da 1a ocorrencia do atual ("SET TERM ^;" -> "^")
        const auto pos = comandoArquivo.find(terminadorAtual);
        if (pos != std::string::npos && pos > 0) terminadorAtual = comandoArquivo.substr(pos - 1, 1);
        std::cout << "Terminador mudou para " << terminadorAtual << std::endl;
        return std::make_unique<Comando>("", iPosInicioComando, usuario, senha, caminhoBD, delayComandos);
    }
    return std::make_unique<Comando>(comando, iPosInicioComando, usuario, senha, caminhoBD, delayComandos);
}

std::string ScriptAtualizacao::scriptPendente() const {
    std::string pendente;
    if (terminadorAtual != ";") pendente += "set term " + terminadorAtual + ";\n";
    for (size_t i = static_cast<size_t>(iPosAtualArquivo); i < script.size(); ++i) pendente += script[i] + "\n";
    return pendente;
}

void ScriptAtualizacao::adicionaComandoExecutado(const Comando& cmd) { listaComandosExecutados.push_back(cmd); }

namespace {
std::string dataHoje() {
    std::time_t agora = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &agora);
#else
    localtime_r(&agora, &local);
#endif
    char buf[11];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", &local);
    return buf;
}
}  // namespace

bool ScriptAtualizacao::gravaDataAlteracao(const std::string& nomeUsuario, int codUsuario) {
    Comando cmd("insert into ATUALIZACAO(DATAULTIMAATUALIZACAO,CODUSUARIO,NOMEUSUARIO) values('" + dataHoje() +
                    "'," + std::to_string(codUsuario) + ",'" + nomeUsuario + "');",
                0, usuario, senha, caminhoBD);
    return cmd.executa() == 0;
}

bool ScriptAtualizacao::gravaDataAlteracao(const std::string& nomeUsuario, int codUsuario,
                                           const std::string& versaoSistema) {
    Comando cmd("insert into ATUALIZACAO(DATAULTIMAATUALIZACAO,CODUSUARIO,NOMEUSUARIO,VERSAO) values('" +
                    dataHoje() + "'," + std::to_string(codUsuario) + ",'" + nomeUsuario + "','" + versaoSistema + "');",
                0, usuario, senha, caminhoBD);
    return cmd.executa() == 0;
}
