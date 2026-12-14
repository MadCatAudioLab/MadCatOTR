// MadCatOTR - idiomas (português e inglês).
//
// Os textos ficam em português no código. tr() devolve o texto em inglês quando o app está em inglês,
// procurando a frase inteira no dicionário (I18n.cpp). Para traduzir um texto novo: escreva em português
// com u8 ("..."), que já passa por tr(), e acrescente a linha português -> inglês no dicionário.
#pragma once

#include <JuceHeader.h>

namespace i18n
{
    bool english();
    void setEnglish (bool);
    bool systemPrefersPortuguese();
    juce::String tr (const juce::String& portuguese);
}

inline juce::String u8 (const char* s)          { return i18n::tr (juce::String::fromUTF8 (s)); }
inline juce::String u8 (const std::string& s)   { return i18n::tr (juce::String::fromUTF8 (s.c_str())); }
inline juce::String u8 (const juce::String& s)  { return i18n::tr (s); }
