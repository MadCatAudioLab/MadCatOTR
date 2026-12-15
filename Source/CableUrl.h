// MadCatOTR - acha o link do pacote do VB-CABLE na página da VB-Audio. C++ puro, para poder testar.
#pragma once

#include <regex>
#include <string>

// A página https://vb-audio.com/Cable/ aponta para "VBCABLE_Driver_PackNN.zip" (NN sobe a cada versão).
// Devolve o link do NN mais alto, no servidor oficial de downloads da VB-Audio; vazio se a página não traz nenhum.
inline std::string madcatPickCablePackUrl (const std::string& html)
{
    static const std::regex re (R"(Download_CABLE/VBCABLE_Driver_Pack(\d+)\.zip)", std::regex::icase);
    long best = -1;
    for (std::sregex_iterator it (html.begin(), html.end(), re), end; it != end; ++it)
    {
        const long n = std::strtol ((*it)[1].str().c_str(), nullptr, 10);
        if (n > best) best = n;
    }
    if (best < 0) return {};
    return "https://download.vb-audio.com/Download_CABLE/VBCABLE_Driver_Pack" + std::to_string (best) + ".zip";
}
