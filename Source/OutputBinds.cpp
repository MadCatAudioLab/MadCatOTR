#include "OutputBinds.h"
#include "AndroidEq.h"
#include "I18n.h"
#include "MicInfo.h"

namespace outputs
{
OutDevice current()
{
    OutDevice d;
   #if JUCE_ANDROID
    // "chave\nnome\n1 se for o alto-falante"
    const auto s = androideq::currentOutput();
    if (s.isEmpty() || s.startsWith ("!")) return d;
    const auto l = juce::StringArray::fromLines (s);
    d.key = l[0]; d.name = l[1]; d.speaker = l[2] == "1";
   #elif JUCE_WINDOWS
    MadcatOutput o;
    if (! madcatDefaultOutput (o)) return d;
    d.key = "win:" + juce::String (o.guid.c_str()).toLowerCase();
    d.name = juce::String (o.name.c_str());
    d.apo = o.apo;
   #else
    // desenvolvimento: um arquivo com chave, nome, alto-falante (0/1) e APO (0/1), um por linha
    const auto path = juce::SystemStats::getEnvironmentVariable ("MADCATOTR_SIM_OUT", {});
    if (path.isEmpty()) return d;
    const auto l = juce::StringArray::fromLines (juce::File (path).loadFileAsString());
    d.key = l[0].trim(); d.name = l[1].trim(); d.speaker = l[2].trim() == "1"; d.apo = l[3].trim() != "0";
   #endif
    return d;
}

juce::String label (const juce::String& key, const juce::String& name)
{
    if (key == "speaker") return u8 ("Alto-falante");
    if (key == "wired") return u8 ("Fone com fio");
    if (name.isNotEmpty()) return name;
    if (key.startsWith ("bt:")) return "Bluetooth";
    if (key.startsWith ("usb:")) return "USB";
    if (key.startsWith ("hdmi")) return "HDMI";
    return u8 ("Saída de áudio");
}

juce::String perDevice (const std::vector<std::pair<juce::String, juce::String>>& sections, const juce::String& elseText)
{
    juce::String t;
    for (auto& [key, text] : sections)
    {
        const auto guid = key.fromFirstOccurrenceOf ("win:", false, false).toLowerCase();
        if (guid.isEmpty() || ! guid.containsOnly ("{}-0123456789abcdef")) continue;
        t << (t.isEmpty() ? "If" : "ElseIf") << ": tolower(deviceGuid) == \"" << guid << "\"\n" << text.trimEnd() << "\n";
    }
    if (t.isEmpty()) return elseText;
    t << "Else:\n" << elseText.trimEnd() << "\nEndIf:\n";
    return t;
}

juce::String toService (const std::vector<OutBind>& binds)
{
    juce::Array<juce::var> list;
    for (auto& b : binds)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("k", b.key);
        o->setProperty ("off", b.off);
        if (! b.off)
        {
            std::vector<float> f, g;
            androideq::bandsFor (b.preset, f, g);
            juce::StringArray fs, gs;
            for (auto x : f) fs.add (juce::String (x, 3));
            for (auto x : g) gs.add (juce::String (x, 3));
            o->setProperty ("p", b.preset.preamp);
            o->setProperty ("f", fs.joinIntoString (","));
            o->setProperty ("g", gs.joinIntoString (","));
        }
        list.add (juce::var (o));
    }
    return juce::JSON::toString (juce::var (list), true);
}
}
