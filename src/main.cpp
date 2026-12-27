// main.cpp - atualizador de banco Firebird 2.1.
//
// Uso:
//   AtualizaFB <nomeUsuario> <senhaSYSDBA> <caminhoBD> [codUsuario] [delay_ms]
//       varre a pasta "scripts" ao lado do executavel
//   AtualizaFB <arquivo.sql> <nomeUsuario> <senhaSYSDBA> <caminhoBD> [codUsuario] [delay_ms]
//       executa um arquivo especifico
//
// Codigos de saida:
//   0 = ok | 1 = configuracao | 2 = cancelado | 3 = erro no script ou no registro
#include "ScriptAtualizacao.h"
#include "Util.h"
#include "Versao.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <set>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

struct Item {
    std::string caminho;
    Versao anterior;   // versao de partida (do nome do arquivo)
    Versao nova;       // versao final, COM sufixo: identifica o script
};

fs::path pastaScripts(const char* argv0) {
    std::error_code ec;
    const fs::path exe = fs::canonical(fs::absolute(argv0), ec);
    if (ec) return fs::current_path() / "scripts";
    return exe.parent_path() / "scripts";
}

bool terminaComSql(const std::string& s) {
    return s.size() >= 4 && util::paraMaiusculas(s.substr(s.size() - 4)) == ".SQL";
}

bool ordenaPorVersao(const Item& a, const Item& b) {
    return comparaVersao(a.nova, b.nova) < 0;
}

// "2026.02.04.05_2" -> "2026.02.04.05"
Versao semSufixo(const Versao& v) {
    return parseVersao(v.texto.substr(0, v.texto.find('_')));
}

// Todas as versoes registradas na ATUALIZACAO, com sufixo.
std::vector<Versao> leVersoesAplicadas(const Credenciais& cred) {
    Comando cmd("SELECT VERSAO FROM ATUALIZACAO;", 0, cred.execucaoUsuario,
                cred.execucaoSenha, cred.caminhoBD);
    std::vector<Versao> aplicadas;
    for (const auto& l : cmd.executaConsulta()) {
        if (l.empty() || !std::isdigit(static_cast<unsigned char>(l[0]))) continue;
        if (l.find('.') == std::string::npos) continue;
        aplicadas.push_back(parseVersao(l));
    }
    return aplicadas;
}

bool jaAplicada(const std::vector<Versao>& aplicadas, const Versao& v) {
    for (const auto& a : aplicadas)
        if (versaoIgual(a, v)) return true;
    return false;
}

// Junta todos os avisos de sequencia, sem perguntar nada.
// Considera os arquivos da pasta E o que ja esta registrado no banco.
std::vector<std::string> buscaAvisos(const std::vector<Item>& fila,
                                     const std::vector<Item>& pendentes,
                                     const std::vector<Versao>& aplicadas) {
    std::vector<std::string> avisos;

    if (aplicadas.empty())
        avisos.push_back("Nenhuma versao lida da tabela ATUALIZACAO. Se o banco nao e "
                         "novo, a consulta pode ter falhado: confira senha e caminho.");

    std::vector<Versao> conhecidas = aplicadas;
    for (const auto& it : fila) conhecidas.push_back(it.nova);

    Versao ultimoGrupo;
    for (const auto& it : pendentes) {
        const Versao grupo = semSufixo(it.nova);
        // Cada grupo (_1, _2, _3...) e verificado uma vez so.
        if (!ultimoGrupo.vazia() && versaoIgual(grupo, ultimoGrupo)) continue;
        ultimoGrupo = grupo;

        std::set<int> sufixos;
        Versao grupoAnterior;   // maior versao conhecida abaixo deste grupo
        for (const auto& v : conhecidas) {
            const Versao b = semSufixo(v);
            if (versaoIgual(b, grupo)) {
                sufixos.insert(v.sufixo);
            } else if (versaoMaior(grupo, b) &&
                       (grupoAnterior.vazia() || versaoMaior(b, grupoAnterior))) {
                grupoAnterior = b;
            }
        }

        // 1) Falta algum _N no grupo?
        std::string faltando;
        const int maior = sufixos.empty() ? 0 : *sufixos.rbegin();
        for (int n = 1; n < maior; ++n)
            if (sufixos.count(n) == 0) faltando += " _" + std::to_string(n);
        if (!faltando.empty())
            avisos.push_back("Falta arquivo no grupo " + grupo.texto + ":" + faltando);

        // 2) O script parte da versao que vem antes dele?
        if (it.anterior.vazia() || grupoAnterior.vazia()) continue;
        const Versao partida = semSufixo(it.anterior);
        if (!versaoIgual(partida, grupoAnterior))
            avisos.push_back("Sequencia quebrada: a versao antes de " + grupo.texto +
                             " e " + grupoAnterior.texto + ", mas " +
                             nomeBase(it.caminho) + " parte de " + partida.texto +
                             " (versao sem SQL ou arquivo faltando)");
    }
    return avisos;
}

char leOpcao(const std::string& pergunta) {
    std::cout << pergunta << std::flush;
    std::string resposta;
    if (!std::getline(std::cin, resposta)) return 'N';
    resposta = util::paraMaiusculas(util::trimJava(resposta));
    return resposta.empty() ? 'N' : resposta[0];
}

// Mostra todos os avisos juntos e pergunta uma vez.
bool confirmaAvisos(const std::vector<std::string>& avisos) {
    if (avisos.empty()) return true;

    std::cout << "ATENCAO: " << avisos.size() << " possivel(is) problema(s):" << std::endl;
    for (size_t i = 0; i < avisos.size(); ++i)
        std::cout << "  " << (i + 1) << ") " << avisos[i] << std::endl;

    std::cout << "\n  [T] Sim para todos\n"
              << "  [U] Confirmar um por um\n"
              << "  [N] Cancelar" << std::endl;
    const char opcao = leOpcao("Opcao [t/u/N]: ");

    if (opcao == 'T') return true;
    if (opcao != 'U') return false;

    for (size_t i = 0; i < avisos.size(); ++i) {
        std::cout << "\n" << (i + 1) << "/" << avisos.size() << ") " << avisos[i]
                  << std::endl;
        if (leOpcao("  Continuar? [s/N]: ") != 'S') return false;
    }
    return true;
}

bool temSql(const std::string& sql) {
    const std::string s = util::paraMaiusculas(sql);
    for (const char* verbo : {"CREATE", "ALTER", "DROP", "RECREATE", "INSERT", "UPDATE",
                              "DELETE", "SELECT", "EXECUTE", "GRANT", "REVOKE", "COMMENT",
                              "DECLARE", "MERGE", "SET GENERATOR", "COMMIT"})
        if (s.find(verbo) != std::string::npos) return true;
    return false;
}

}  // namespace

int main(int argc, char* argv[]) {
    const int base = (argc > 1 && terminaComSql(argv[1])) ? 1 : 0;
    if (argc - base < 4) {
        std::cerr << "Uso:\n"
                  << "  " << argv[0] << " <nomeUsuario> <senhaSYSDBA> <caminhoBD> "
                     "[codUsuario] [delay_ms]\n"
                  << "  " << argv[0] << " <arquivo.sql> <nomeUsuario> <senhaSYSDBA> "
                     "<caminhoBD> [codUsuario] [delay_ms]\n";
        return 1;
    }

    Credenciais cred;
    cred.nomeUsuario   = argv[base + 1];
    cred.execucaoSenha = argv[base + 2];
    cred.caminhoBD     = argv[base + 3];
    cred.codUsuario    = (argc > base + 4) ? argv[base + 4] : "0";
    const int delay    = (argc > base + 5) ? std::stoi(argv[base + 5]) : 500;

    std::cout << "Banco: " << cred.caminhoBD << std::endl;
    std::cout << "Executando como: " << cred.execucaoUsuario << std::endl;
    std::cout << "Rastreando como: " << cred.nomeUsuario << std::endl;

    // ---- Arquivos ----
    std::vector<std::string> arquivos;
    if (base == 1) {
        arquivos.push_back(argv[1]);
    } else {
        const fs::path dir = pastaScripts(argv[0]);
        std::cout << "Pasta de scripts: " << dir.string() << std::endl;
        std::error_code ec;
        if (!fs::is_directory(dir, ec)) {
            std::cerr << "Pasta nao encontrada: " << dir.string() << std::endl;
            return 1;
        }
        for (const auto& entrada : fs::directory_iterator(dir, ec)) {
            if (!entrada.is_regular_file()) continue;
            const std::string caminho = entrada.path().string();
            if (terminaComSql(caminho)) arquivos.push_back(caminho);
        }
    }

    std::vector<Item> fila;
    for (const auto& a : arquivos) {
        Item it;
        it.caminho  = a;
        it.anterior = versaoAnteriorDoNomeArquivo(a);
        it.nova     = versaoNovaDoNomeArquivo(a);
        if (it.nova.vazia()) {
            std::cout << "IGNORADO (nome fora do padrao): " << nomeBase(a) << std::endl;
            continue;
        }
        fila.push_back(it);
    }
    if (fila.empty()) {
        std::cout << "Nenhum script valido encontrado." << std::endl;
        return 0;
    }
    std::sort(fila.begin(), fila.end(), ordenaPorVersao);

    // ---- Pendentes ----
    const std::vector<Versao> aplicadas = leVersoesAplicadas(cred);
    std::cout << "Versoes registradas na ATUALIZACAO: " << aplicadas.size() << std::endl;

    std::vector<Item> pendentes;
    for (const auto& it : fila) {
        if (jaAplicada(aplicadas, it.nova))
            std::cout << "JA APLICADO: " << nomeBase(it.caminho) << std::endl;
        else
            pendentes.push_back(it);
    }
    if (pendentes.empty()) {
        std::cout << "Banco ja esta atualizado. Nada a fazer." << std::endl;
        return 0;
    }

    std::cout << "\n" << pendentes.size() << " script(s) a aplicar:" << std::endl;
    for (const auto& it : pendentes)
        std::cout << "  " << nomeBase(it.caminho) << "  (" << it.nova.texto << ")"
                  << std::endl;
    std::cout << std::endl;

    // ---- Avisos: tudo junto, antes de aplicar qualquer coisa ----
    if (!confirmaAvisos(buscaAvisos(fila, pendentes, aplicadas))) {
        std::cout << "Execucao cancelada. Nenhum script foi aplicado." << std::endl;
        return 2;
    }

    // ---- Aplica, parando no primeiro erro ----
    int aplicados = 0;
    for (const auto& it : pendentes) {
        std::cout << "\n== Aplicando " << nomeBase(it.caminho) << " ==" << std::endl;

        ScriptAtualizacao script(it.caminho, cred, delay);
        if (!script.carregado()) return 1;

        while (auto cmd = script.buscaProximoComando()) {
            if (!temSql(cmd->getCodigoSql())) continue;

            const int ret = cmd->executa();
            if (ret != 0) {
                std::cout << "\nERRO em " << nomeBase(it.caminho) << " na linha "
                          << (cmd->getLinha() + 1) << " (codigo " << ret << ")\n"
                          << "Comando:\n" << cmd->getCodigoSql() << "\n"
                          << "Mensagem:\n" << cmd->getMsgRetorno() << "\n\n"
                          << "A versao " << it.nova.texto
                          << " NAO foi registrada na ATUALIZACAO." << std::endl;
                return 3;
            }
            std::cout << "  OK (linha " << (cmd->getLinha() + 1) << ", "
                      << cmd->getCodigoSql().size() << " bytes)" << std::endl;
            script.adicionaComandoExecutado(*cmd);
        }

        if (!script.gravaDataAlteracao(cred.nomeUsuario, std::stoi(cred.codUsuario),
                                       it.nova.texto)) {
            std::cout << "\nERRO: o script rodou, mas a versao " << it.nova.texto
                      << " nao foi gravada na ATUALIZACAO." << std::endl;
            return 3;
        }
        std::cout << "  Registrado na ATUALIZACAO: " << it.nova.texto << std::endl;
        ++aplicados;
    }

    std::cout << "\nConcluido. Scripts aplicados: " << aplicados << std::endl;
    return 0;
}
