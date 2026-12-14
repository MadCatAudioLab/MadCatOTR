// MadCatOTR - pede elevação (UAC) para dar permissão de escrita na pasta de config do APO.
// Arquivo separado do JUCE para não misturar <windows.h> com os cabeçalhos do JUCE.
#ifdef _WIN32

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <string>

// Executa, como administrador:  icacls "<pasta>" /grant *S-1-5-32-545:(OI)(CI)M
// S-1-5-32-545 = grupo Usuários (vale em Windows de qualquer idioma). M = modificar.
bool madcatRunElevatedGrant (const wchar_t* dirPath, unsigned long& exitCode)
{
    std::wstring dir (dirPath);
    while (! dir.empty() && (dir.back() == L'\\' || dir.back() == L'/'))
        dir.pop_back();

    std::wstring params = L"\"" + dir + L"\" /grant *S-1-5-32-545:(OI)(CI)M";

    SHELLEXECUTEINFOW sei {};
    sei.cbSize = sizeof (sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NO_CONSOLE;
    sei.lpVerb = L"runas";
    sei.lpFile = L"icacls.exe";
    sei.lpParameters = params.c_str();
    sei.nShow = SW_HIDE;

    if (! ShellExecuteExW (&sei) || sei.hProcess == nullptr)
        return false;

    WaitForSingleObject (sei.hProcess, 30000);
    DWORD code = 1;
    GetExitCodeProcess (sei.hProcess, &code);
    CloseHandle (sei.hProcess);
    exitCode = code;
    return true;
}

// Quantos dispositivos estão com o Equalizer APO instalado (marcados no Device Selector).
// O APO cria uma subchave por dispositivo em HKLM\SOFTWARE\EqualizerAPO\Child APOs. -1 = não deu para ler.
int madcatApoDeviceCount()
{
    HKEY key = nullptr;
    const LONG r = RegOpenKeyExW (HKEY_LOCAL_MACHINE, L"SOFTWARE\\EqualizerAPO\\Child APOs", 0,
                                  KEY_READ | KEY_WOW64_64KEY, &key);
    if (r == ERROR_FILE_NOT_FOUND) return 0;
    if (r != ERROR_SUCCESS) return -1;
    DWORD subKeys = 0;
    const LONG q = RegQueryInfoKeyW (key, nullptr, nullptr, nullptr, &subKeys, nullptr, nullptr,
                                     nullptr, nullptr, nullptr, nullptr, nullptr);
    RegCloseKey (key);
    return q == ERROR_SUCCESS ? (int) subKeys : -1;
}

#endif
