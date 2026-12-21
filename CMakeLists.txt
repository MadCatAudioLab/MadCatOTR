cmake_minimum_required(VERSION 3.22)

# Versão do app WINDOWS (a do Android fica em android/VERSION)
project(MadCatOTR VERSION 0.9.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: runtime estático, o .exe roda sem instalar o Visual C++ Redistributable
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# ---- JUCE ------------------------------------------------------------------------------------
# Por padrão baixa o JUCE 9.0.7 do GitHub na primeira configuração.
# Para usar uma cópia local:  cmake -B build -DMADCAT_JUCE_DIR=C:/caminho/JUCE
set(MADCAT_JUCE_DIR "" CACHE PATH "Pasta de uma cópia local do JUCE (opcional)")
if(MADCAT_JUCE_DIR)
    add_subdirectory(${MADCAT_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.7
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

# ---- núcleo do EQ (C++ puro) e testes -------------------------------------------------------
add_library(madcat_eq STATIC Source/EqCore.cpp Source/FrCurve.cpp Source/Squig.cpp Source/EasyFit.cpp)
target_include_directories(madcat_eq PUBLIC Source)

add_executable(eq_tests Tests/EqTests.cpp)
target_link_libraries(eq_tests PRIVATE madcat_eq)
enable_testing()
add_test(NAME eq_tests COMMAND eq_tests)

# ---- app -------------------------------------------------------------------------------------
juce_add_gui_app(MadCatOTR
    PRODUCT_NAME "MadCatOTR"
    COMPANY_NAME "MadCat Audio Lab"
    BUNDLE_ID "com.madcataudiolab.madcatotr"
    ICON_BIG Resources/icon.png
    VERSION ${PROJECT_VERSION})

juce_generate_juce_header(MadCatOTR)

juce_add_binary_data(MadCatOTRData SOURCES
    Resources/cat.jpg Resources/targets.json Resources/iems.bin
    Resources/paw/paw_a.mp3 Resources/paw/paw_b.mp3 Resources/paw/paw_c.mp3 Resources/paw/paw_d.mp3 Resources/paw/paw_e.mp3
    Resources/paw/paw_f.mp3 Resources/paw/paw_h.mp3 Resources/paw/paw_x.mp3 Resources/paw/paw_r.mp3
    Resources/rooms/rooms.json Resources/rooms/room_A.wav Resources/rooms/room_B.wav Resources/rooms/room_D.wav)

target_sources(MadCatOTR PRIVATE
    Source/Main.cpp
    Source/MainComponent.cpp
    Source/EqGraph.cpp
    Source/BandList.cpp
    Source/Theme.cpp
    Source/ApoBridge.cpp
    Source/ApoElevate_win.cpp
    Source/PresetStore.cpp
    Source/Targets.cpp
    Source/AutoEqService.cpp
    Source/IrStore.cpp
    Source/Panels.cpp
    Source/I18n.cpp
    Source/PhoneImage.cpp
    Source/RoomSim.cpp
    Source/Updater.cpp
    Source/AndroidEq.cpp
    Source/FilePick.cpp
    Source/RoomEngine.cpp
    Source/PawEgg.cpp
    Source/OutputBinds.cpp)

# Mostra no PC a tela do celular (layout estreito, sem as abas IR e Sala), para testar o visual do Android.
option(MADCAT_PREVIEW_MOBILE "Layout do celular no PC" OFF)
if(MADCAT_PREVIEW_MOBILE)
    target_compile_definitions(MadCatOTR PRIVATE MADCAT_PREVIEW_MOBILE=1)
endif()

target_compile_definitions(MadCatOTR PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:MadCatOTR,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:MadCatOTR,JUCE_VERSION>"
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(MadCatOTR
    PRIVATE
        madcat_eq
        MadCatOTRData
        juce::juce_gui_basics
        juce::juce_audio_basics
        juce::juce_audio_formats
        juce::juce_audio_devices
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(WIN32)
    target_link_libraries(MadCatOTR PRIVATE shell32 advapi32 ole32)
    if(MSVC)
        target_link_options(MadCatOTR PRIVATE /MAP:MadCatOTR.map)   # só para achar o lugar de uma falha pelo endereço
    endif()
endif()
