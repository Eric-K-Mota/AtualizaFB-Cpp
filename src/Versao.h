// Versao.h - leitura e comparacao das versoes do nome do arquivo.
//
// Formato: atualizacao_<anterior>-<nova>[_N].sql
// A comparacao e NUMERICA campo a campo, com o sufixo _N separado. Comparar
// como texto daria errado: "2025.10.27.03" contra "2025.10.27.00_1" devolve
// o inverso do correto, porque '_' vem depois dos digitos na tabela ASCII.
#pragma once

#include <string>
#include <vector>

struct Versao {
    std::vector<long> campos;   // 2025, 10, 27, 0
    int sufixo = 0;             // de "_1" -> 1 ; ausente -> 0
    std::string texto;          // "2025.10.27.00_1"

    bool vazia() const { return campos.empty(); }
};

Versao parseVersao(const std::string& texto);

// -1 se a < b, 0 se iguais, 1 se a > b.
int comparaVersao(const Versao& a, const Versao& b);

inline bool versaoMaior(const Versao& a, const Versao& b) { return comparaVersao(a, b) > 0; }
inline bool versaoIgual(const Versao& a, const Versao& b) { return comparaVersao(a, b) == 0; }

Versao versaoNovaDoNomeArquivo(const std::string& caminho);
Versao versaoAnteriorDoNomeArquivo(const std::string& caminho);
std::string nomeBase(const std::string& caminho);
