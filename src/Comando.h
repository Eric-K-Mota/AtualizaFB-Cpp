// Comando.h - executa um comando SQL via isql do Firebird.
#pragma once

#include <string>
#include <vector>

class Comando {
public:
    Comando(const std::string& sql, int linha, const std::string& usuario,
            const std::string& senha, const std::string& caminhoBD);
    Comando(const std::string& sql, int linha, const std::string& usuario,
            const std::string& senha, const std::string& caminhoBD, int delay);

    // Executa via isql. Retorna o codigo de saida do processo (com -b, o isql
    // devolve diferente de zero no primeiro erro).
    int executa();

    // Executa uma CONSULTA e devolve as linhas do resultado, sem cabecalho.
    // Usa a opcao -o do isql para gravar o resultado em arquivo.
    // Devolve vetor vazio se nao houver resultado ou se houver erro.
    std::vector<std::string> executaConsulta();

    bool commit() { return false; }
    bool rollback() { return false; }

    const std::string& getCodigoSql() const { return codigoSql; }
    int getTipoAlteracao() const { return tipoAlteracao; }
    const std::string& getMsgRetorno() const { return msgRetorno; }
    int getLinha() const { return linha; }
    int getCodRetorno() const { return codRetorno; }
    const std::string& getOsName() const { return osName; }
    void setOsName(const std::string& nome) { osName = nome; }

protected:
    std::string codigoSql;
    int tipoAlteracao = 0;  // 1 = consulta, 2 = alteracao
    int codRetorno = 0;
    std::string msgRetorno;
    int linha = 0;
    std::string osName;

private:
    void inicializa(const std::string& sql, int linha, const std::string& usuario,
                    const std::string& senha, const std::string& caminhoBD);

    std::string usuario;
    std::string senha;
    std::string caminhoBD;
    int delayComando = 500;
};
