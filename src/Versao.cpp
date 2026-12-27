// Versao.cpp - leitura e comparacao das versoes do nome do arquivo.
#include "Versao.h"

#include <algorithm>
#include <cctype>

namespace {

// "2025.10.27.00_1" -> campos {2025,10,27,0}, sufixo "1"
void separa(const std::string& texto, std::vector<long>& campos, int& sufixo) {
    const auto posUnd = texto.find('_');
    const std::string base = (posUnd == std::string::npos) ? texto : texto.substr(0, posUnd);

    if (posUnd != std::string::npos) {
        try { sufixo = std::stoi(texto.substr(posUnd + 1)); }
        catch (...) { sufixo = 0; }
    }

    size_t inicio = 0;
    while (inicio <= base.size()) {
        const auto ponto = base.find('.', inicio);
        const std::string parte = (ponto == std::string::npos)
                                      ? base.substr(inicio)
                                      : base.substr(inicio, ponto - inicio);
        if (parte.empty()) break;
        try { campos.push_back(std::stol(parte)); }
        catch (...) { campos.push_back(0); }
        if (ponto == std::string::npos) break;
        inicio = ponto + 1;
    }
}

std::string semExtensao(std::string nome) {
    std::string baixo = nome;
    std::transform(baixo.begin(), baixo.end(), baixo.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    const auto posSql = baixo.rfind(".SQL");
    if (posSql != std::string::npos) nome = nome.substr(0, posSql);
    return nome;
}

}  // namespace

Versao parseVersao(const std::string& texto) {
    Versao v;
    v.texto = texto;
    if (texto.empty()) return v;
    separa(texto, v.campos, v.sufixo);
    return v;
}

int comparaVersao(const Versao& a, const Versao& b) {
    if (a.campos.empty() && b.campos.empty()) return 0;
    if (a.campos.empty()) return -1;
    if (b.campos.empty()) return 1;

    const size_t n = std::max(a.campos.size(), b.campos.size());
    for (size_t i = 0; i < n; ++i) {
        const long ca = (i < a.campos.size()) ? a.campos[i] : 0;
        const long cb = (i < b.campos.size()) ? b.campos[i] : 0;
        if (ca < cb) return -1;
        if (ca > cb) return 1;
    }
    if (a.sufixo < b.sufixo) return -1;
    if (a.sufixo > b.sufixo) return 1;
    return 0;
}

std::string nomeBase(const std::string& caminho) {
    const auto barraWin = caminho.find_last_of('\\');
    const auto barraNix = caminho.find_last_of('/');
    const auto barra = (barraWin == std::string::npos)
                           ? barraNix
                           : ((barraNix == std::string::npos)
                                  ? barraWin
                                  : std::max(barraWin, barraNix));
    return (barra == std::string::npos) ? caminho : caminho.substr(barra + 1);
}

// "atualizacao_2025.06.06.01-2025.10.27.00_1.sql" -> "2025.10.27.00_1"
Versao versaoNovaDoNomeArquivo(const std::string& caminho) {
    const std::string nome = semExtensao(nomeBase(caminho));
    const auto posTraco = nome.rfind('-');
    if (posTraco == std::string::npos) return Versao{};
    return parseVersao(nome.substr(posTraco + 1));
}

// "atualizacao_2024.04.16.00_3-2024.07.02.00_1.sql" -> "2024.04.16.00_3"
Versao versaoAnteriorDoNomeArquivo(const std::string& caminho) {
    const std::string nome = semExtensao(nomeBase(caminho));
    const auto posTraco = nome.rfind('-');
    if (posTraco == std::string::npos) return Versao{};

    // O primeiro '_' separa o prefixo "atualizacao" da versao. Um rfind('_')
    // pegaria o '_' do sufixo _3 e devolveria apenas "3".
    const std::string esquerda = nome.substr(0, posTraco);
    const auto posUnd = esquerda.find('_');
    if (posUnd == std::string::npos) return Versao{};
    return parseVersao(esquerda.substr(posUnd + 1));
}
