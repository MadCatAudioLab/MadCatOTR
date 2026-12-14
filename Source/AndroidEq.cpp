#include "AndroidEq.h"
#include "RoomEngine.h"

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
}

bool supported() { return true; }

void apply (bool on, const eq::Preset& p, double extraPreampDb)
{
    auto* env = juce::getEnv();
    auto cls = eqClass (env);
    if (cls == nullptr) return;
    std::vector<float> f, g;
    bandsFor (p, f, g);
    auto jf = toJava (env, f), jg = toJava (env, g);
    static jmethodID m = env->GetStaticMethodID (cls, "apply", "(ZF[F[F)V");
    env->CallStaticVoidMethod (cls, m, (jboolean) on, (jfloat) (p.preamp + extraPreampDb), jf, jg);
    clear (env);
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
    s.room = parts[3] == "1";
    auto rest = str;
    for (int i = 0; i < 4; ++i) rest = rest.fromFirstOccurrenceOf (";", false, false);
    s.error = rest;
    return s;
}

juce::String takeCrashReport()
{
    auto* env = juce::getEnv();
    auto cls = eqClass (env);
    if (cls == nullptr) return {};
    static jmethodID m = env->GetStaticMethodID (cls, "takeCrashReport", "()Ljava/lang/String;");
    auto js = (jstring) env->CallStaticObjectMethod (cls, m);
    clear (env);
    if (js == nullptr) return {};
    const char* utf = env->GetStringUTFChars (js, nullptr);
    auto str = juce::String::fromUTF8 (utf);
    env->ReleaseStringUTFChars (js, utf);
    env->DeleteLocalRef (js);
    return str;
}

void setRoom (bool on, bool ask)
{
    auto* env = juce::getEnv();
    auto cls = eqClass (env);
    if (cls == nullptr) return;
    static jmethodID m = env->GetStaticMethodID (cls, "setRoom", "(ZZ)V");
    env->CallStaticVoidMethod (cls, m, (jboolean) on, (jboolean) ask);
    clear (env);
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
} // namespace androideq

// Chamado pela thread de captura (android/java/RoomCapture): processa o bloco no motor C++.
extern "C" JNIEXPORT void JNICALL Java_com_madcataudiolab_madcatotr_RoomCapture_nativeProcess (JNIEnv* env, jclass, jfloatArray arr, jint frames)
{
    if (auto* p = (float*) env->GetPrimitiveArrayCritical (arr, nullptr))
    {
        RoomEngine::get().process (p, (int) frames);
        env->ReleasePrimitiveArrayCritical (arr, p, 0);
    }
}

namespace androideq
{
#else
bool supported() { return false; }
void setRoom (bool, bool) {}
juce::String takeCrashReport() { return {}; }
void apply (bool, const eq::Preset&, double) {}
Status status() { return {}; }
void setGlobalMode (bool) {}
#endif
}
