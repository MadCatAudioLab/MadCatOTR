// MadCatOTR - microfones do Windows (para a aba Microfone): nome, taxa de amostragem e se o Equalizer APO
// está instalado nele. Lido do registro, sem COM. Implementado em ApoElevate_win.cpp (fora do Windows: vazio).
#pragma once

#include <string>
#include <vector>

struct MadcatMic
{
    std::wstring guid, name;
    unsigned rate = 0;     // taxa do formato padrão do Windows (0 = não deu para ler)
    bool apo = false;      // Equalizer APO instalado neste microfone (marcado no Device Selector)
};

std::vector<MadcatMic> madcatListMics();
