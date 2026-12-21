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

// Taxa dentro do valor DeviceFormat do registro. O WAVEFORMATEX vem depois de um cabeçalho de tamanho variável:
// procura o começo em que formato, canais e taxa fazem sentido. 0 = não reconheceu.
inline unsigned madcatRateFromFormat (const unsigned char* d, unsigned long size)
{
    auto u16 = [d] (unsigned long i) { return (unsigned) d[i] | ((unsigned) d[i + 1] << 8); };
    for (unsigned long o : { 12ul, 8ul, 0ul, 4ul, 16ul })
    {
        if (o + 16 > size) continue;
        const unsigned tag = u16 (o), ch = u16 (o + 2), rate = u16 (o + 4) | (u16 (o + 6) << 16), bits = u16 (o + 14);
        if ((tag == 1 || tag == 3 || tag == 0xFFFE) && ch >= 1 && ch <= 32 && rate >= 8000 && rate <= 768000 && bits >= 8 && bits <= 64)
            return rate;
    }
    return 0;
}

std::vector<MadcatMic> madcatListMics();

// Saída de áudio padrão do Windows (perfil por saída). false = nenhuma.
struct MadcatOutput
{
    std::wstring guid, name;
    bool apo = false;      // Equalizer APO instalado nesta saída
};
bool madcatDefaultOutput (MadcatOutput& out);
