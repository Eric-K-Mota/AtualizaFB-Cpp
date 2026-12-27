// Comando.cpp - executa SQL no Firebird 2.1 chamando o isql.
#include "Comando.h"
#include "Util.h"

#include <cctype>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>

#ifndef _WIN32
#include <sys/wait.h>
#endif

namespace fs = std::filesystem;

namespace {
std::string lerConcatenado(const std::string& caminho) {
    std::ifstream in(caminho);
    std::string linha, resultado;
    while (std::getline(in, linha)) {
        if (!linha.empty() && linha.back() == '\r') linha.pop_back();
        resultado += linha;
    }
    return resultado;
}

void dormir(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

// Espera o arquivo aparecer e parar de crescer: o cmd.exe pode devolver o
// controle antes de o buffer do isql descer ao disco.
void esperaArquivo(const std::string& caminho) {
    for (int tentativa = 0; tentativa < 20; ++tentativa) {
        std::error_code ecTam;
        const auto tam1 = fs::exists(caminho, ecTam)
                              ? static_cast<long long>(fs::file_size(caminho, ecTam))
                              : 0LL;
        dormir(100);
        const auto tam2 = fs::exists(caminho, ecTam)
                              ? static_cast<long long>(fs::file_size(caminho, ecTam))
                              : 0LL;
        if (tam1 == tam2 && tentativa > 0) break;
    }
}
}  // namespace

Comando::Comando(const std::string& sql, int linha, const std::string& usuario,
                 const std::string& senha, const std::string& caminhoBD) {
    inicializa(sql, linha, usuario, senha, caminhoBD);
}

Comando::Comando(const std::string& sql, int linha, const std::string& usuario,
                 const std::string& senha, const std::string& caminhoBD, int delay) {
    inicializa(sql, linha, usuario, senha, caminhoBD);
    if (delay >= 0) delayComando = delay;
}

void Comando::inicializa(const std::string& sql, int lin, const std::string& usr,
                         const std::string& pwd, const std::string& bd) {
    const std::string u = util::paraMaiusculas(sql);
    if (u.find("DELETE") == std::string::npos && u.find("SET") == std::string::npos &&
        u.find("UPDATE") == std::string::npos && u.find("INSERT") == std::string::npos)
        tipoAlteracao = 1;
    else
        tipoAlteracao = 2;
    codigoSql = sql;
    linha = lin;
    usuario = usr;
    senha = pwd;
    caminhoBD = bd;
    osName = util::nomeSistemaOperacional();
}

int Comando::executa() {
    const bool windows = util::paraMaiusculas(osName).find("WINDOWS") != std::string::npos;
    const std::string dir = windows ? "C:\\temp" : "/tmp";
    const std::string sep = windows ? "\\" : "/";
    const std::string arqSql = dir + sep + "sqltemp.sql";
    const std::string arqSaida = dir + sep + "sqltemp.out";
    const std::string arqErro = dir + sep + "sqltemp.err";

    try {
        std::error_code ec;
        if (!fs::exists(dir) && !fs::create_directory(dir, ec))
            std::cout << "ERRO AO CRIAR DIRETORIO TEMPORARIO ! (" << dir << ")" << std::endl;

        {
            std::ofstream out(arqSql, std::ios::binary | std::ios::trunc);
            if (!out) return 0;
            out << codigoSql;
        }

        dormir(delayComando);

        std::string cmd;
        if (windows)
            cmd = "isql.exe -b -m -i \"" + arqSql + "\" -user " + usuario +
                  " -password " + senha + " " + caminhoBD;
        else
            cmd = "/$FB_HOME/bin/isql -b -m -i \"" + arqSql + "\" -user " + usuario +
                  " -password " + senha + " " + caminhoBD;
        cmd += " >\"" + arqSaida + "\" 2>\"" + arqErro + "\"";

        int status = std::system(cmd.c_str());
        int codRetornoProcesso = status;
#ifndef _WIN32
        if (status != -1 && WIFEXITED(status)) codRetornoProcesso = WEXITSTATUS(status);
#endif

        esperaArquivo(arqSaida);

        const std::string msgErro = lerConcatenado(arqErro);
        const std::string msgSaida = lerConcatenado(arqSaida);

        std::string msgTudo = msgErro;
        if (!msgSaida.empty()) {
            if (!msgTudo.empty()) msgTudo += "\n";
            msgTudo += msgSaida;
        }
        msgRetorno = msgTudo;

        const std::string chave = "SQLCODE = ";
        const auto pos = msgTudo.find(chave);
        if (pos != std::string::npos && pos > 0) {
            std::string sqlcode;
            for (size_t i = pos + chave.size(); i + 1 < msgTudo.size(); ++i) {
                const char c = msgTudo[i];
                if (c == '-') {
                    sqlcode += c;
                } else {
                    if (!std::isdigit(static_cast<unsigned char>(c))) break;
                    sqlcode += c;
                }
            }
            if (!sqlcode.empty() && sqlcode != "-") {
                try {
                    size_t usados = 0;
                    const int valor = std::stoi(sqlcode, &usados);
                    if (usados == sqlcode.size()) codRetorno = valor;
                } catch (const std::exception&) {
                    std::cout << "Erro ao transformar o SQLCODE do retorno em numero !"
                              << std::endl;
                }
            }
        }

        fs::remove(arqSql, ec);
        fs::remove(arqSaida, ec);
        fs::remove(arqErro, ec);

        if (codRetornoProcesso != 0)
            codRetorno = codRetornoProcesso;
        else
            codRetorno = msgSaida.empty() ? codRetornoProcesso : codRetorno;

        return codRetorno;
    } catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
    }
    return 0;
}

std::vector<std::string> Comando::executaConsulta() {
    const bool windows = util::paraMaiusculas(osName).find("WINDOWS") != std::string::npos;
    const std::string dir = windows ? "C:\\temp" : "/tmp";
    const std::string sep = windows ? "\\" : "/";
    const std::string arqSql = dir + sep + "sqltemp.sql";
    const std::string arqRes = dir + sep + "sqltemp.result";
    const std::string arqErro = dir + sep + "sqltemp.err";

    std::vector<std::string> linhas;

    try {
        std::error_code ec;
        if (!fs::exists(dir) && !fs::create_directory(dir, ec))
            std::cout << "ERRO AO CRIAR DIRETORIO TEMPORARIO ! (" << dir << ")" << std::endl;

        // O isql com -o ACRESCENTA ao arquivo: apagar antes e obrigatorio,
        // senao a leitura traria resultado de execucoes anteriores.
        fs::remove(arqRes, ec);
        fs::remove(arqErro, ec);

        // Grava o SQL garantindo que o comando termina em ';' e com quebra de
        // linha: sem o ';' o isql responde "Expected end of statement".
        {
            std::ofstream out(arqSql, std::ios::binary | std::ios::trunc);
            if (!out) return linhas;
            std::string sql = codigoSql;
            if (util::trimJava(sql).find(';') == std::string::npos) sql += ";";
            if (sql.empty() || sql.back() != '\n') sql += "\n";
            out << sql;
        }

        dormir(delayComando);

        std::string cmd;
        if (windows)
            cmd = "isql.exe -b -m -i \"" + arqSql + "\" -o \"" + arqRes + "\" -user " +
                  usuario + " -password " + senha + " " + caminhoBD;
        else
            cmd = "/$FB_HOME/bin/isql -b -m -i \"" + arqSql + "\" -o \"" + arqRes +
                  "\" -user " + usuario + " -password " + senha + " " + caminhoBD;
        cmd += " 2>\"" + arqErro + "\"";

        std::system(cmd.c_str());

        esperaArquivo(arqRes);

        msgRetorno = lerConcatenado(arqErro);

        // Le todas as linhas nao vazias, sem filtrar cabecalho. Quem interpreta
        // o resultado escolhe a linha que e dado (comeca com digito).
        std::ifstream in(arqRes);
        std::string linha;
        while (std::getline(in, linha)) {
            if (!linha.empty() && linha.back() == '\r') linha.pop_back();
            const std::string t = util::trimJava(linha);
            if (t.empty()) continue;
            linhas.push_back(t);
        }

        fs::remove(arqSql, ec);
        fs::remove(arqRes, ec);
        fs::remove(arqErro, ec);
    } catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
    }
    return linhas;
}
