#include "../Source/CableUrl.h"
#include <cstdio>

static int fails = 0;
#define CHECK(c) do { if (! (c)) { std::printf ("FALHOU: %s (linha %d)\n", #c, __LINE__); ++fails; } } while (0)

int main()
{
    const std::string pre = "https://download.vb-audio.com/Download_CABLE/VBCABLE_Driver_Pack";
    CHECK (madcatPickCablePackUrl ("").empty());
    CHECK (madcatPickCablePackUrl ("<a href='x.zip'>sem nada</a>").empty());
    CHECK (madcatPickCablePackUrl ("<a href=\"" + pre + "46.zip\">x</a>") == pre + "46.zip");
    // escolhe o número mais alto, não o primeiro (10 > 9 e 46 > 43)
    CHECK (madcatPickCablePackUrl ("a " + pre + "43.zip b " + pre + "46.zip c " + pre + "45.zip") == pre + "46.zip");
    CHECK (madcatPickCablePackUrl ("a " + pre + "9.zip b " + pre + "10.zip") == pre + "10.zip");
    // outro servidor ou outro arquivo não conta
    CHECK (madcatPickCablePackUrl ("https://exemplo.com/Download_CABLE/Outro_Pack99.zip").empty());
    std::printf (fails == 0 ? "CableUrl OK\n" : "CableUrl COM FALHAS\n");
    return fails == 0 ? 0 : 1;
}
