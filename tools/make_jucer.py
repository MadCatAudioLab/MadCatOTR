#!/usr/bin/env python3
"""Gera android/MadCatOTR.jucer (projeto do Projucer para o Android) a partir do CMakeLists.txt.

O CMake do JUCE não gera projetos Android, então o Android usa o exportador do Projucer. Para não manter
duas listas de arquivos, este script lê do CMakeLists.txt a versão, os .cpp do app e os recursos, e monta o
.jucer. O CI roda o script, depois "Projucer --resave" (gera android/Builds/Android) e o Gradle.

Uso: python3 tools/make_jucer.py [--juce CAMINHO_DO_JUCE] [--keystore ARQ --storepass S --alias A --keypass K]
"""
import argparse, hashlib, os, re, sys
from xml.sax.saxutils import quoteattr

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(ROOT, "android")

MODULES = ["juce_core", "juce_events", "juce_data_structures", "juce_graphics", "juce_gui_basics",
           "juce_audio_basics", "juce_audio_formats", "juce_dsp"]

# Serviço do EQ global e da sala (captura), religar depois de reiniciar e permissões (ver android/java).
MANIFEST = """<manifest>
  <uses-permission android:name="android.permission.MODIFY_AUDIO_SETTINGS"/>
  <uses-permission android:name="android.permission.FOREGROUND_SERVICE"/>
  <uses-permission android:name="android.permission.FOREGROUND_SERVICE_SPECIAL_USE"/>
  <uses-permission android:name="android.permission.POST_NOTIFICATIONS"/>
  <uses-permission android:name="android.permission.RECEIVE_BOOT_COMPLETED"/>
  <uses-permission android:name="android.permission.RECORD_AUDIO"/>
  <uses-permission android:name="android.permission.FOREGROUND_SERVICE_MEDIA_PROJECTION"/>
  <application>
    <service android:name="com.madcataudiolab.madcatotr.EqService" android:exported="false" android:foregroundServiceType="specialUse|mediaProjection">
      <property android:name="android.app.PROPERTY_SPECIAL_USE_FGS_SUBTYPE" android:value="Applies the user's headphone equalizer to the audio of other apps (DynamicsProcessing)."/>
    </service>
    <!-- O Projucer completa o PRIMEIRO <activity> como a tela principal do app. No JUCE 9 (sem notificações push)
         ela é android.app.Activity: por isso vem declarada aqui antes da nossa tela de autorização. Sem isso a
         autorização virava a tela inicial (0.4.0 a 0.4.4); com com.rmsl.juce.JuceActivity o app fechava ao abrir
         (essa classe só existe com push). O CI confere o manifest gerado. -->
    <activity android:name="android.app.Activity"/>
    <activity android:name="com.madcataudiolab.madcatotr.CaptureConsentActivity" android:exported="false"
              android:theme="@android:style/Theme.Translucent.NoTitleBar"/>
    <receiver android:name="com.madcataudiolab.madcatotr.BootReceiver" android:exported="true">
      <intent-filter>
        <action android:name="android.intent.action.BOOT_COMPLETED"/>
        <action android:name="android.intent.action.MY_PACKAGE_REPLACED"/>
      </intent-filter>
    </receiver>
  </application>
</manifest>"""


def uid(s):
    return hashlib.md5(s.encode()).hexdigest()[:6]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--juce", default="../JUCE", help="pasta do JUCE (relativa a android/ ou absoluta)")
    ap.add_argument("--keystore", default="")
    ap.add_argument("--storepass", default="")
    ap.add_argument("--alias", default="")
    ap.add_argument("--keypass", default="")
    a = ap.parse_args()

    cm = open(os.path.join(ROOT, "CMakeLists.txt"), encoding="utf-8").read()
    version = re.search(r"project\(MadCatOTR VERSION ([0-9.]+)", cm).group(1)
    major, minor, patch = (list(map(int, version.split("."))) + [0, 0, 0])[:3]
    version_code = major * 10000 + minor * 100 + patch

    srcs = re.search(r"target_sources\(MadCatOTR PRIVATE(.*?)\)", cm, re.S).group(1).split()
    srcs = [s for s in srcs if not s.endswith("_win.cpp")]
    res = re.search(r"juce_add_binary_data\(MadCatOTRData SOURCES(.*?)\)", cm, re.S).group(1).split()
    core = re.search(r"add_library\(madcat_eq STATIC(.*?)\)", cm, re.S).group(1).split()
    core = [s for s in core if s.endswith(".cpp")]

    headers = sorted("Source/" + f for f in os.listdir(os.path.join(ROOT, "Source")) if f.endswith(".h"))

    def file_el(path, compile_, resource):
        return '      <FILE id=%s name=%s compile="%d" resource="%d" file=%s/>' % (
            quoteattr(uid(path)), quoteattr(os.path.basename(path)), compile_, resource, quoteattr("../" + path))

    src_items = [file_el(s, 1, 0) for s in core + srcs] + [file_el(h, 0, 0) for h in headers]
    res_items = [file_el(r, 0, 1) for r in res] + [file_el("Resources/icon.png", 0, 0)]

    juce = a.juce.replace("\\", "/")
    sign = ""
    if a.keystore:
        sign = ' androidKeyStore=%s androidKeyStorePass=%s androidKeyAlias=%s androidKeyAliasPass=%s' % (
            quoteattr(a.keystore), quoteattr(a.storepass), quoteattr(a.alias), quoteattr(a.keypass))

    defines = " ".join([
        "JUCE_WEB_BROWSER=0", "JUCE_USE_CURL=0", "JUCE_DISPLAY_SPLASH_SCREEN=0",
        'JUCE_APPLICATION_NAME_STRING="\\"MadCatOTR\\""',
        'JUCE_APPLICATION_VERSION_STRING="\\"%s\\""' % version,
    ])

    xml = f"""<?xml version="1.0" encoding="UTF-8"?>
<!-- Gerado por tools/make_jucer.py a partir do CMakeLists.txt. Não edite à mão. -->
<JUCERPROJECT id="MCOTR1" name="MadCatOTR" projectType="guiapp" version="{version}"
              bundleIdentifier="com.madcataudiolab.madcatotr" companyName="MadCat Audio Lab"
              cppLanguageStandard="20" jucerFormatVersion="1" displaySplashScreen="0"
              includeBinaryInJuceHeader="1" defines={quoteattr(defines)}>
  <MAINGROUP id="MGRP01" name="MadCatOTR">
    <GROUP id="GSRC01" name="Source">
{chr(10).join(src_items)}
    </GROUP>
    <GROUP id="GRES01" name="Resources">
{chr(10).join(res_items)}
    </GROUP>
  </MAINGROUP>
  <MODULES>
{chr(10).join(f'    <MODULE id="{m}" showAllCode="1" useLocalCopy="0" useGlobalPath="0"/>' for m in MODULES)}
  </MODULES>
  <JUCEOPTIONS JUCE_STRICT_REFCOUNTEDPOINTER="1"/>
  <EXPORTFORMATS>
    <ANDROIDSTUDIO targetFolder="Builds/Android" androidMinimumSDK="29" androidTargetSDK="35"
                   androidVersionCode="{version_code}" androidAdditionalJavaFolders="java"
                   androidScreenOrientation="unspecified" androidInternetNeeded="1"
                   androidReadMediaAudioPermission="0" androidReadMediaImagesPermission="0"
                   androidReadMediaVideoPermission="0" androidExternalWriteNeeded="0"
                   androidPushNotifications="0" bigIcon="{uid('Resources/icon.png')}"
                   androidManifestCustomXmlElements={quoteattr(MANIFEST)}{sign}>
      <CONFIGURATIONS>
        <CONFIGURATION isDebug="0" name="Release" targetName="MadCatOTR" optimisation="3"
                       androidArchitectures="arm64-v8a armeabi-v7a x86_64"/>
      </CONFIGURATIONS>
      <MODULEPATHS>
{chr(10).join(f'        <MODULEPATH id="{m}" path="{juce}/modules"/>' for m in MODULES)}
      </MODULEPATHS>
    </ANDROIDSTUDIO>
  </EXPORTFORMATS>
</JUCERPROJECT>
"""
    os.makedirs(OUT_DIR, exist_ok=True)
    with open(os.path.join(OUT_DIR, "MadCatOTR.jucer"), "w", encoding="utf-8") as f:
        f.write(xml)
    print("android/MadCatOTR.jucer", version, version_code)


if __name__ == "__main__":
    main()
