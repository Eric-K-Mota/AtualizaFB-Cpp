// Util.h - pequenas funcoes que reproduzem o comportamento de metodos Java.
#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace util {

inline std::string paraMaiusculas(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return s;
}

// Equivalente a String.trim() do Java.
inline std::string trimJava(const std::string& s) {
    size_t ini = 0, fim = s.size();
    while (ini < fim && static_cast<unsigned char>(s[ini]) <= ' ') ++ini;
    while (fim > ini && static_cast<unsigned char>(s[fim - 1]) <= ' ') --fim;
    return s.substr(ini, fim - ini);
}

// Equivalente a String.split("\n") do Java (descarta vazios do final).
inline std::vector<std::string> splitJava(const std::string& texto, char sep = '\n') {
    if (texto.empty()) return {""};
    std::vector<std::string> partes;
    std::string atual;
    for (char c : texto) {
        if (c == sep) { partes.push_back(atual); atual.clear(); }
        else atual += c;
    }
    partes.push_back(atual);
    while (!partes.empty() && partes.back().empty()) partes.pop_back();
    return partes;
}

// Equivalente a System.getProperty("os.name") para a regra "contem WINDOWS".
inline std::string nomeSistemaOperacional() {
#ifdef _WIN32
    return "Windows";
#else
    return "Linux";
#endif
}

}  // namespace util
