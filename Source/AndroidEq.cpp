#include "AndroidEq.h"

#include <cmath>

namespace androideq
{
void bandsFor (const eq::Preset& p, std::vector<float>& cutoffs, std::vector<float>& gainsDb)
{
    // 96 faixas de 20 Hz a 20 kHz (cerca de 1/10 de oitava); a primeira começa em 0 Hz e a última vai até o fim.
    cutoffs.clear();
    gainsDb.clear();
    const double fs = 48000.0, lo = 20.0, hi = 20000.0;
    const double step = std::pow (hi / lo, 1.0 / (kBands - 1));
    for (int i = 0; i < kBands; ++i)
    {
        const double centre = lo * std::pow (step, i);
        const double upper = i == kBands - 1 ? fs / 2.0 : centre * std::sqrt (step);
        cutoffs.push_back ((float) upper);
        gainsDb.push_back ((float) eq::presetResponseDb (p, centre, fs));
    }
}

#if JUCE_ANDROID
} // namespace androideq

#include <jni.h>
namespace juce { JNIEnv* getEnv() noexcept; }   // do juce_core (juce_JNIHelpers_android), não exposto nos headers públicos

namespace androideq
{
namespace
{
    // Classe Java do app (android/java), pelo class loader da thread (a de mensagens do JUCE é a principal do app).
    jclass eqClass (JNIEnv* env)
    {
        static jclass cls = nullptr;
        if (cls != nullptr) return cls;
        jclass threadCls = env->FindClass ("java/lang/Thread");
        jobject thread = env->CallStaticObjectMethod (threadCls, env->GetStaticMethodID (threadCls, "currentThread", "()Ljava/lang/Thread;"));
        jobject cl = env->CallObjectMethod (thread, env->GetMethodID (threadCls, "getContextClassLoader", "()Ljava/lang/ClassLoader;"));
        jclass clCls = env->FindClass ("java/lang/ClassLoader");
        jstring name = env->NewStringUTF ("com.madcataudiolab.madcatotr.MadCatEq");
        auto local = cl != nullptr ? (jclass) env->CallObjectMethod (cl, env->GetMethodID (clCls, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;"), name)
                                   : nullptr;
        if (env->ExceptionCheck()) { env->ExceptionClear(); local = nullptr; }
        if (local == nullptr)   // plano B: FindClass direto
        {
            local = env->FindClass ("com/madcataudiolab/madcatotr/MadCatEq");
            if (env->ExceptionCheck()) { env->ExceptionClear(); local = nullptr; }
        }
        if (local != nullptr) cls = (jclass) env->NewGlobalRef (local);
        for (jobject o : { (jobject) name, (jobject) clCls, cl, thread, (jobject) threadCls, (jobject) local })
            if (o != nullptr) env->DeleteLocalRef (o);
        return cls;
    }

    jfloatArray toJava (JNIEnv* env, const std::vector<float>& v)
    {
        auto a = env->NewFloatArray ((jsize) v.size());
        env->SetFloatArrayRegion (a, 0, (jsize) v.size(), v.data());
        return a;
    }

    void clear (JNIEnv* env) { if (env->ExceptionCheck()) env->ExceptionClear(); }

    // Chama um método estático String f(String...) do MadCatEq. Sem a classe ou com exceção: "!" + motivo.
    juce::String callString (const char* method, const char* sig, std::initializer_list<juce::String> args)
    {
        auto* env = juce::getEnv();
        auto cls = eqClass (env);
        if (cls == nullptr) return "!MadCatEq.java";
        auto m = env->GetStaticMethodID (cls, method, sig);
        if (m == nullptr) { clear (env); return juce::String ("!") + method; }
        std::vector<jvalue> jargs;
        std::vector<jstring> refs;
        for (auto& a : args)
        {
            refs.push_back (env->NewStringUTF (a.toRawUTF8()));
            jvalue v; v.l = refs.back(); jargs.push_back (v);
        }
        auto js = (jstring) env->CallStaticObjectMethodA (cls, m, jargs.data());
        juce::String out;
        if (env->ExceptionCheck()) { env->ExceptionClear(); out = juce::String ("!exception in ") + method; }
        else if (js != nullptr)
        {
            const char* utf = env->GetStringUTFChars (js, nullptr);
            out = juce::String::fromUTF8 (utf);
            env->ReleaseStringUTFChars (js, utf);
        }
        if (js != nullptr) env->DeleteLocalRef (js);
        for (auto r : refs) env->DeleteLocalRef (r);
        return out;
    }
}

juce::String copyFromUri (const juce::String& uri, const juce::File& destDir)
{
    return callString ("copyFromUri", "(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;", { uri, destDir.getFullPathName() });
}

juce::String displayName (const juce::String& uri)
{
    const auto r = callString ("displayName", "(Ljava/lang/String;)Ljava/lang/String;", { uri });
    return r.startsWith ("!") ? juce::String() : r;
}

juce::String copyToUri (const juce::File& src, const juce::String& uri)
{
    return callString ("copyToUri", "(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;", { src.getFullPathName(), uri });
}

juce::String installUpdate (const juce::String& url)
{
    return callString ("installUpdate", "(Ljava/lang/String;)Ljava/lang/String;", { url });
}

juce::String playSound (const juce::String& path)
{
    return callString ("playSound", "(Ljava/lang/String;)Ljava/lang/String;", { path });
}

bool supported() { return true; }

juce::String setBinds (const juce::String& json) { return callString ("setBinds", "(Ljava/lang/String;)Ljava/lang/String;", { json }); }
juce::String currentOutput() { return callString ("currentOutput", "()Ljava/lang/String;", {}); }

void apply (bool on, const eq::Preset& p, double extraPreampDb, const juce::String& liveKey)
{
    auto* env = juce::getEnv();
    auto cls = eqClass (env);
    if (cls == nullptr) return;
    std::vector<float> f, g;
    bandsFor (p, f, g);
    auto jf = toJava (env, f), jg = toJava (env, g);
    static jmethodID m = env->GetStaticMethodID (cls, "apply", "(ZF[F[FLjava/lang/String;)V");
    auto jk = env->NewStringUTF (liveKey.toRawUTF8());
    env->CallStaticVoidMethod (cls, m, (jboolean) on, (jfloat) (p.preamp + extraPreampDb), jf, jg, jk);
    clear (env);
    env->DeleteLocalRef (jk);
    env->DeleteLocalRef (jf);
    env->DeleteLocalRef (jg);
}

Status status()
{
    Status s;
    auto* env = juce::getEnv();
    auto cls = eqClass (env);
    if (cls == nullptr) { s.error = "MadCatEq.java"; return s; }
    static jmethodID m = env->GetStaticMethodID (cls, "status", "()Ljava/lang/String;");
    auto js = (jstring) env->CallStaticObjectMethod (cls, m);
    clear (env);
    if (js == nullptr) return s;
    const char* utf = env->GetStringUTFChars (js, nullptr);
    const auto str = juce::String::fromUTF8 (utf);
    env->ReleaseStringUTFChars (js, utf);
    env->DeleteLocalRef (js);
    juce::StringArray parts;
    parts.addTokens (str, ";", {});
    s.running = parts[0] == "1";
    s.sessions = parts[1].getIntValue();
    s.global = parts[2] == "1";
    s.error = str.fromFirstOccurrenceOf (";", false, false).fromFirstOccurrenceOf (";", false, false).fromFirstOccurrenceOf (";", false, false);
    return s;
}

void setGlobalMode (bool global)
{
    auto* env = juce::getEnv();
    auto cls = eqClass (env);
    if (cls == nullptr) return;
    static jmethodID m = env->GetStaticMethodID (cls, "setGlobalMode", "(Z)V");
    env->CallStaticVoidMethod (cls, m, (jboolean) global);
    clear (env);
}
#else
juce::String copyFromUri (const juce::String&, const juce::File&) { return "!android only"; }
juce::String displayName (const juce::String&) { return {}; }
juce::String copyToUri (const juce::File&, const juce::String&) { return "android only"; }
juce::String installUpdate (const juce::String&) { return "!android only"; }
juce::String playSound (const juce::String&) { return "!android only"; }
bool supported() { return false; }
void apply (bool, const eq::Preset&, double, const juce::String&) {}
juce::String setBinds (const juce::String&) { return {}; }
juce::String currentOutput() { return {}; }
Status status() { return {}; }
void setGlobalMode (bool) {}
#endif
}
