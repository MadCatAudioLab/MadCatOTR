#include "FilePick.h"

namespace filepick
{
#if JUCE_ANDROID
static juce::File cacheDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("picked");
    d.createDirectory();
    return d;
}

juce::Array<juce::File> results (const juce::FileChooser& fc)
{
    juce::Array<juce::File> out;
    for (auto& url : fc.getURLResults())
    {
        if (url.isLocalFile()) { out.add (url.getLocalFile()); continue; }
        const auto doc = juce::AndroidDocument::fromDocument (url);
        auto name = juce::File::createLegalFileName (doc.getInfo().getName());
        if (name.isEmpty()) name = "file";
        auto in = doc.createInputStream();
        if (in == nullptr) continue;
        auto f = cacheDir().getChildFile (name);
        f.deleteFile();
        juce::FileOutputStream os (f);
        if (os.failedToOpen()) continue;
        os.writeFromInputStream (*in, -1);
        os.flush();
        out.add (f);
    }
    return out;
}

juce::File saveTarget (const juce::FileChooser& fc, const juce::String& suggestedName)
{
    if (fc.getURLResults().isEmpty()) return {};
    const auto url = fc.getURLResults()[0];
    if (url.isLocalFile()) return url.getLocalFile();
    auto name = juce::AndroidDocument::fromDocument (url).getInfo().getName();
    if (name.isEmpty()) name = suggestedName;
    auto f = cacheDir().getChildFile (juce::File::createLegalFileName (name));
    f.deleteFile();
    return f;
}

bool commit (const juce::FileChooser& fc, const juce::File& written)
{
    if (fc.getURLResults().isEmpty()) return false;
    const auto url = fc.getURLResults()[0];
    if (url.isLocalFile()) return true;
    auto out = juce::AndroidDocument::fromDocument (url).createOutputStream();
    juce::FileInputStream in (written);
    if (out == nullptr || in.failedToOpen()) return false;
    out->writeFromInputStream (in, -1);
    out->flush();
    return true;
}
#else
juce::Array<juce::File> results (const juce::FileChooser& fc) { return fc.getResults(); }
juce::File saveTarget (const juce::FileChooser& fc, const juce::String&) { return fc.getResult(); }
bool commit (const juce::FileChooser&, const juce::File&) { return true; }
#endif

juce::String openFilter (const juce::String& desktopPatterns)
{
   #if JUCE_ANDROID
    juce::ignoreUnused (desktopPatterns);
    return {};
   #else
    return desktopPatterns;
   #endif
}

juce::File result (const juce::FileChooser& fc)
{
    const auto r = results (fc);
    return r.isEmpty() ? juce::File() : r[0];
}
}
