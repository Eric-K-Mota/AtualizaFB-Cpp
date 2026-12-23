// ScriptAtualizacao.h - divisor de scripts SQL para Firebird 2.1.
//
// Modelo "repasse fiel": o divisor recorta o arquivo em blocos e entrega o
// texto como esta no .sql. A unica linha que ele reescreve e a de SET TERM,
// para normalizar "SET TERM^;" / "SET TERM ^;" / "SET TERM ^ ;" numa forma
// que o isql aceite.
#pragma once

#include "Comando.h"

#include <memory>
#include <string>
#include <vector>

// Credenciais separadas:
//   execucao -> aplicam os scripts (usuario fixo, senha vem do parametro)
//   rastreio -> nome que vai para a tabela ATUALIZACAO
struct Credenciais {
    std::string execucaoUsuario = "SYSDBA";
    std::string execucaoSenha;   // preenchida em tempo de execucao
    std::string caminhoBD;
    std::string nomeUsuario;     // ATUALIZACAO.NOMEUSUARIO
    std::string codUsuario;      // ATUALIZACAO.CODUSUARIO
};

class ScriptAtualizacao {
public:
    explicit ScriptAtualizacao(const std::string& nomeArquivo);
    ScriptAtualizacao(const std::string& nomeArquivo, const std::string& usuario,
                      const std::string& senha, const std::string& caminhoBD);
    ScriptAtualizacao(const std::string& nomeArquivo, const std::string& usuario,
                      const std::string& senha, const std::string& caminhoBD, int delay);
    ScriptAtualizacao(const std::string& nomeArquivo, const Credenciais& cred, int delay);

    const Credenciais& getCredenciais() const { return cred; }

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

    // Le a linha 'pos' como "SET TERM X". Aceita "SET TERM^;", "SET TERM ^;"
    // e "SET TERM ^ ;". Devolve o terminador encontrado ('^' ou ';'), ou ""
    // se a linha nao for um SET TERM.
    std::string lerSetTerm(int pos);

    // A linha fecha um comando se TERMINA com o terminador atual.
    bool linhaTermina(const std::string& linha) const;

    // Reescreve a linha como "SET TERM <terminador> ;" (forma que o isql aceita).
    void normalizaSetTerm(int pos, const std::string& terminador);

    std::vector<std::string> script;
    bool scriptCarregado = false;
    int iPosInicio = 0;
    int iPosFim = 0;
    Credenciais cred;
    std::string terminadorAtual = ";";
    int delayComandos = 0;
};
