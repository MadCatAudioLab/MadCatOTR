// MadCatOTR - pede elevação (UAC) para dar permissão de escrita na pasta de config do APO.
// Arquivo separado do JUCE para não misturar <windows.h> com os cabeçalhos do JUCE.
#ifdef _WIN32

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <mmdeviceapi.h>
#include <string>
#include <vector>
#include <cwctype>
#include "MicInfo.h"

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

// Abre o próprio MadCatOTR como administrador (um pedido do Windows). false = não abriu ou foi cancelado.
bool madcatRunElevatedSelf (const wchar_t* exe, const wchar_t* params)
{
    SHELLEXECUTEINFOW sei {};
    sei.cbSize = sizeof (sei);
    sei.fMask = SEE_MASK_NOASYNC;
    sei.lpVerb = L"runas";
    sei.lpFile = exe;
    sei.lpParameters = params;
    sei.nShow = SW_SHOWNORMAL;
    if (ShellExecuteExW (&sei)) return true;
    return GetLastError() == ERROR_CANCELLED;   // a pessoa disse "Não": não é falta do arquivo
}

// Roda um programa como administrador (um pedido do Windows) e espera ele terminar.
// Devolve: 0 = rodou (exitCode preenchido); 1 = não abriu; 2 = a pessoa disse "Não" no pedido do Windows; 3 = passou do tempo (o programa segue rodando).
int madcatRunElevatedWait (const wchar_t* exe, const wchar_t* params, const wchar_t* dir, unsigned long timeoutMs, unsigned long& exitCode)
{
    SHELLEXECUTEINFOW sei {};
    sei.cbSize = sizeof (sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = L"runas";
    sei.lpFile = exe;
    sei.lpParameters = params;
    sei.lpDirectory = dir;
    sei.nShow = SW_SHOWNORMAL;
    if (! ShellExecuteExW (&sei) || sei.hProcess == nullptr)
        return GetLastError() == ERROR_CANCELLED ? 2 : 1;

    const DWORD w = WaitForSingleObject (sei.hProcess, timeoutMs);
    int result = 3;
    if (w == WAIT_OBJECT_0)
    {
        DWORD code = 1;
        GetExitCodeProcess (sei.hProcess, &code);
        exitCode = code;
        result = 0;
    }
    CloseHandle (sei.hProcess);
    return result;
}

// Abre o Device Selector com os módulos do Qt dele (pasta que contém "platforms"), sem variáveis do Qt de outros programas.
bool madcatRunDeviceSelector (const wchar_t* exe, const wchar_t* dir, const wchar_t* qtPlugins)
{
    for (auto* v : { L"QT_QPA_PLATFORM", L"QT_QPA_PLATFORMTHEME", L"QT_STYLE_OVERRIDE", L"QT_PLUGIN_PATH", L"QT_QPA_PLATFORM_PLUGIN_PATH" })
        SetEnvironmentVariableW (v, nullptr);
    if (qtPlugins != nullptr && *qtPlugins != 0)
    {
        SetEnvironmentVariableW (L"QT_PLUGIN_PATH", qtPlugins);
        SetEnvironmentVariableW (L"QT_QPA_PLATFORM_PLUGIN_PATH", (std::wstring (qtPlugins) + L"\\platforms").c_str());
    }
    std::wstring cmd = L"\"" + std::wstring (exe) + L"\"";
    STARTUPINFOW si {};
    si.cb = sizeof (si);
    PROCESS_INFORMATION pi {};
    if (! CreateProcessW (exe, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, dir, &si, &pi)) return false;
    CloseHandle (pi.hThread);
    CloseHandle (pi.hProcess);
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

// ---- microfones ------------------------------------------------------------------------------
namespace
{
    std::wstring lower (std::wstring s) { for (auto& c : s) c = (wchar_t) std::towlower (c); return s; }

    std::wstring regString (HKEY key, const wchar_t* name)
    {
        DWORD type = 0, size = 0;
        if (RegQueryValueExW (key, name, nullptr, &type, nullptr, &size) != ERROR_SUCCESS || size == 0) return {};
        if (type != REG_SZ && type != REG_EXPAND_SZ && type != REG_MULTI_SZ) return {};
        std::vector<wchar_t> buf (size / sizeof (wchar_t) + 2, 0);
        if (RegQueryValueExW (key, name, nullptr, &type, (LPBYTE) buf.data(), &size) != ERROR_SUCCESS) return {};
        // REG_MULTI_SZ: junta tudo (só procuramos texto dentro)
        for (size_t i = 0; i + 1 < buf.size(); ++i) if (buf[i] == 0 && buf[i + 1] != 0) buf[i] = L' ';
        return std::wstring (buf.data());
    }

    // O Equalizer APO se registra no FxProperties do dispositivo com o CLSID dele.
    bool fxHasEqualizerApo (HKEY dev)
    {
        static const std::wstring clsid = L"{eacd2258-fcac-4ff4-b36d-419e924a6d79}";
        HKEY fx = nullptr;
        if (RegOpenKeyExW (dev, L"FxProperties", 0, KEY_READ | KEY_WOW64_64KEY, &fx) != ERROR_SUCCESS) return false;
        bool found = false;
        wchar_t name[256];
        for (DWORD i = 0; ! found; ++i)
        {
            DWORD len = 256;
            if (RegEnumValueW (fx, i, name, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
            found = lower (regString (fx, name)).find (clsid) != std::wstring::npos;
        }
        RegCloseKey (fx);
        return found;
    }

    bool childApoHas (const std::wstring& guid)
    {
        HKEY k = nullptr;
        if (RegOpenKeyExW (HKEY_LOCAL_MACHINE, (L"SOFTWARE\\EqualizerAPO\\Child APOs\\" + guid).c_str(), 0,
                           KEY_READ | KEY_WOW64_64KEY, &k) != ERROR_SUCCESS) return false;
        RegCloseKey (k);
        return true;
    }
}

// Nome como o Windows mostra: "Alto-falantes (Realtek Audio)".
static std::wstring deviceName (HKEY props)
{
    const auto desc = regString (props, L"{a45c254e-df1c-4efd-8020-67d146a850e0},2");    // "Microfone"
    const auto iface = regString (props, L"{b3f8fa53-0004-438e-9003-51a46e139bfc},6");   // "Realtek Audio"
    return iface.empty() ? desc : (desc.empty() ? iface : desc + L" (" + iface + L")");
}

bool madcatDefaultOutput (MadcatOutput& out)
{
    const HRESULT init = CoInitializeEx (nullptr, COINIT_APARTMENTTHREADED);
    std::wstring id;
    IMMDeviceEnumerator* en = nullptr;
    if (SUCCEEDED (CoCreateInstance (__uuidof (MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof (IMMDeviceEnumerator), (void**) &en)) && en != nullptr)
    {
        IMMDevice* dev = nullptr;
        if (SUCCEEDED (en->GetDefaultAudioEndpoint (eRender, eMultimedia, &dev)) && dev != nullptr)
        {
            LPWSTR s = nullptr;
            if (SUCCEEDED (dev->GetId (&s)) && s != nullptr) { id = s; CoTaskMemFree (s); }
            dev->Release();
        }
        en->Release();
    }
    if (SUCCEEDED (init)) CoUninitialize();

    const auto brace = id.rfind (L'{');   // "{0.0.0.00000000}.{guid}"
    if (brace == std::wstring::npos) return false;
    out.guid = id.substr (brace);
    out.name.clear();
    out.apo = childApoHas (out.guid);

    HKEY dev = nullptr;
    if (RegOpenKeyExW (HKEY_LOCAL_MACHINE, (L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\MMDevices\\Audio\\Render\\" + out.guid).c_str(),
                       0, KEY_READ | KEY_WOW64_64KEY, &dev) == ERROR_SUCCESS)
    {
        HKEY props = nullptr;
        if (RegOpenKeyExW (dev, L"Properties", 0, KEY_READ | KEY_WOW64_64KEY, &props) == ERROR_SUCCESS)
        {
            out.name = deviceName (props);
            RegCloseKey (props);
        }
        out.apo = out.apo || fxHasEqualizerApo (dev);
        RegCloseKey (dev);
    }
    return true;
}

std::vector<MadcatMic> madcatListMics()
{
    std::vector<MadcatMic> out;
    HKEY cap = nullptr;
    if (RegOpenKeyExW (HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\MMDevices\\Audio\\Capture",
                       0, KEY_READ | KEY_WOW64_64KEY, &cap) != ERROR_SUCCESS) return out;
    wchar_t sub[256];
    for (DWORD i = 0;; ++i)
    {
        DWORD len = 256;
        if (RegEnumKeyExW (cap, i, sub, &len, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        HKEY dev = nullptr;
        if (RegOpenKeyExW (cap, sub, 0, KEY_READ | KEY_WOW64_64KEY, &dev) != ERROR_SUCCESS) continue;

        DWORD state = 0, sz = sizeof (state);
        const bool active = RegQueryValueExW (dev, L"DeviceState", nullptr, nullptr, (LPBYTE) &state, &sz) == ERROR_SUCCESS
                            && state == 1;   // DEVICE_STATE_ACTIVE
        if (active)
        {
            MadcatMic m;
            m.guid = sub;
            HKEY props = nullptr;
            if (RegOpenKeyExW (dev, L"Properties", 0, KEY_READ | KEY_WOW64_64KEY, &props) == ERROR_SUCCESS)
            {
                m.name = deviceName (props);
                // PKEY_AudioEngine_DeviceFormat: WAVEFORMATEX, com um cabeçalho de 8 ou 12 bytes antes
                BYTE fmt[128];
                DWORD fsz = sizeof (fmt), type = 0;
                if (RegQueryValueExW (props, L"{f19f064d-082c-4e27-bc73-6882a1bb8e4c},0", nullptr, &type, fmt, &fsz) == ERROR_SUCCESS
                    && type == REG_BINARY)
                    m.rate = madcatRateFromFormat (fmt, fsz);
                RegCloseKey (props);
            }
            m.apo = fxHasEqualizerApo (dev) || childApoHas (m.guid);
            out.push_back (m);
        }
        RegCloseKey (dev);
    }
    RegCloseKey (cap);
    return out;
}

#endif
