// ScriptAtualizacao.cpp - divisor de scripts SQL para Firebird 2.1.
//
// Cada bloco devolvido vai ao isql com o SET TERM que ele precisa: um bloco
// que fecha com '^' so roda se o isql souber, antes, que '^' e o terminador.
#include "ScriptAtualizacao.h"
#include "Util.h"

#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iostream>

ScriptAtualizacao::ScriptAtualizacao(const std::string& nomeArquivo) {
    carregaArquivo(nomeArquivo);
}

ScriptAtualizacao::ScriptAtualizacao(const std::string& nomeArquivo, const std::string& usr,
                                     const std::string& pwd, const std::string& bd, int delay)
    : delayComandos(delay) {
    cred.execucaoUsuario = usr;
    cred.execucaoSenha = pwd;
    cred.caminhoBD = bd;
    cred.nomeUsuario = usr;
    carregaArquivo(nomeArquivo);
}

ScriptAtualizacao::ScriptAtualizacao(const std::string& nomeArquivo, const Credenciais& c,
                                     int delay)
    : cred(c), delayComandos(delay) {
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

// "SET TERM^;", "SET TERM ^;" e "SET TERM ^ ;" -> "^"
// "SET TERM ;^" e "SET TERM ; ^"              -> ";"
std::string ScriptAtualizacao::lerSetTerm(int pos) {
    if (pos < 0 || pos >= static_cast<int>(script.size())) return "";
    const std::string t = util::paraMaiusculas(util::trimJava(script[pos]));
    if (t.rfind("SET TERM", 0) != 0) return "";

    size_t i = std::string("SET TERM").size();
    while (i < t.size() && t[i] == ' ') ++i;   // pula espacos, se houver
    if (i >= t.size()) return "";              // "SET TERM" sem valor
    return std::string(1, t[i]);
}

void ScriptAtualizacao::normalizaSetTerm(int pos, const std::string& terminador) {
    // "SET TERM ; ;" e forma invalida: o terminador da propria linha nao pode
    // ser o que acabou de ser definido. O certo e fechar com o terminador
    // anterior, que neste ponto ainda esta em terminadorAtual.
    if (terminador == ";") {
        script[pos] = "SET TERM ; " + terminadorAtual;
        return;
    }
    script[pos] = "SET TERM " + terminador + " ;";
}

bool ScriptAtualizacao::linhaTermina(const std::string& linha) const {
    const std::string t = util::trimJava(linha);
    if (terminadorAtual == ";") {
        return t.find(";") != std::string::npos;
    }
    if (t.size() < terminadorAtual.size()) return false;
    return t.compare(t.size() - terminadorAtual.size(), terminadorAtual.size(),
                     terminadorAtual) == 0;
}

std::unique_ptr<Comando> ScriptAtualizacao::buscaProximoComando() {
    if (!scriptCarregado) {
        std::cout << "E necessario ler o script antes de buscar os comandos !" << std::endl;
        std::exit(1);
    }

    const int tamanho = static_cast<int>(script.size());

    // Pula linhas vazias ate achar o inicio de um bloco.
    while (iPosInicio < tamanho && util::trimJava(script[iPosInicio]).empty())
        ++iPosInicio;
    if (iPosInicio >= tamanho) return nullptr;

    // Se a abertura for SET TERM, ela define o terminador do bloco que vem.
    // A linha e consumida aqui e reposta logo abaixo, na forma normalizada:
    // e o unico jeito de o isql saber que '^' fecha o bloco, inclusive nos
    // comandos seguintes (o SET TERM do arquivo ja ficou para tras).
    if (const std::string termo = lerSetTerm(iPosInicio); !termo.empty()) {
        normalizaSetTerm(iPosInicio, termo);
        terminadorAtual = (termo == ";") ? ";" : termo;
        ++iPosInicio;
        while (iPosInicio < tamanho && util::trimJava(script[iPosInicio]).empty())
            ++iPosInicio;
        if (iPosInicio >= tamanho) return nullptr;
    }

    std::string comandoArquivo;

    // Repoe o SET TERM no topo do bloco sempre que o terminador nao for ';'.
    if (terminadorAtual != ";")
        comandoArquivo += "SET TERM " + terminadorAtual + " ;\n";

    int posTerminador = iPosInicio;
    for (iPosFim = iPosInicio; iPosFim < tamanho; ++iPosFim) {
        comandoArquivo += script[iPosFim] + "\n";
        if (linhaTermina(script[iPosFim])) {
            posTerminador = iPosFim;
            break;
        }
    }

    // A linha seguinte pode ser "SET TERM ; ^": entra no mesmo comando e
    // devolve o terminador ao isql.
    int proximo = posTerminador + 1;
    if (proximo < tamanho) {
        if (const std::string termo = lerSetTerm(proximo); !termo.empty()) {
            normalizaSetTerm(proximo, termo);
            comandoArquivo += script[proximo] + "\n";
            terminadorAtual = (termo == ";") ? ";" : termo;
            ++proximo;
        }
    }

    const int iPosInicioComando = iPosInicio;
    iPosAtualArquivo = iPosInicioComando;
    iPosInicio = proximo;   // sempre avanca: nao repete comando

    if (util::trimJava(comandoArquivo).empty()) return nullptr;

    return std::make_unique<Comando>(comandoArquivo, iPosInicioComando,
                                     cred.execucaoUsuario, cred.execucaoSenha,
                                     cred.caminhoBD, delayComandos);
}

std::string ScriptAtualizacao::scriptPendente() const {
    std::string pendente;
    for (size_t i = static_cast<size_t>(iPosAtualArquivo); i < script.size(); ++i)
        pendente += script[i] + "\n";
    return pendente;
}

void ScriptAtualizacao::adicionaComandoExecutado(const Comando& cmd) {
    listaComandosExecutados.push_back(cmd);
}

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
    Comando cmd("insert into ATUALIZACAO(DATAULTIMAATUALIZACAO,CODUSUARIO,NOMEUSUARIO) values('" +
                    dataHoje() + "'," + std::to_string(codUsuario) + ",'" + nomeUsuario + "');",
                0, cred.execucaoUsuario, cred.execucaoSenha, cred.caminhoBD);
    return cmd.executa() == 0;
}

bool ScriptAtualizacao::gravaDataAlteracao(const std::string& nomeUsuario, int codUsuario,
                                           const std::string& versaoSistema) {
    Comando cmd(
        "insert into ATUALIZACAO(DATAULTIMAATUALIZACAO,CODUSUARIO,NOMEUSUARIO,VERSAO) values('" +
            dataHoje() + "'," + std::to_string(codUsuario) + ",'" + nomeUsuario + "','" +
            versaoSistema + "');",
        0, cred.execucaoUsuario, cred.execucaoSenha, cred.caminhoBD);
    return cmd.executa() == 0;
}
