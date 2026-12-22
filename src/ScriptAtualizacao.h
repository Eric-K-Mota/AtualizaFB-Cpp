// ScriptAtualizacao.h - porte fiel de org.soma.util.ScriptAtualizacao (Java).
#pragma once

#include "Comando.h"

#include <memory>
#include <string>
#include <vector>

class ScriptAtualizacao {
public:
    explicit ScriptAtualizacao(const std::string& nomeArquivo);
    ScriptAtualizacao(const std::string& nomeArquivo, const std::string& usuario,
                      const std::string& senha, const std::string& caminhoBD);
    ScriptAtualizacao(const std::string& nomeArquivo, const std::string& usuario,
                      const std::string& senha, const std::string& caminhoBD, int delay);

    std::unique_ptr<Comando> buscaProximoComando();  // nullptr quando acabou
    std::string scriptPendente() const;
    void adicionaComandoExecutado(const Comando& cmd);
    bool gravaDataAlteracao(const std::string& nomeUsuario, int codUsuario);
    bool gravaDataAlteracao(const std::string& nomeUsuario, int codUsuario,
                            const std::string& versaoSistema);

    bool carregado() const { return scriptCarregado; }

protected:
    int iPosAtualArquivo = 0;
    std::vector<Comando> listaComandosExecutados;

private:
    void carregaArquivo(const std::string& nomeArquivo);

    std::vector<std::string> script;
    bool scriptCarregado = false;
    int iPosInicio = 0;
    int iPosFim = 1;
    std::string usuario;
    std::string senha;
    std::string caminhoBD;
    std::string terminadorAtual = ";";
    int delayComandos = 0;
};
