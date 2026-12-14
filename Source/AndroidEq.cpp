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
namespace
{
    // Classe Java do app (android/java). Carregada pelo class loader do app, que funciona em qualquer thread.
    jclass eqClass (JNIEnv* env)
    {
        static jclass cls = nullptr;
        if (cls != nullptr) return cls;
        auto ctx = juce::getAppContext();
        if (ctx.get() == nullptr) return nullptr;
        jclass ctxCls = env->GetObjectClass (ctx.get());
        jmethodID getCl = env->GetMethodID (ctxCls, "getClassLoader", "()Ljava/lang/ClassLoader;");
        jobject cl = env->CallObjectMethod (ctx.get(), getCl);
        jclass clCls = env->FindClass ("java/lang/ClassLoader");
        jmethodID load = env->GetMethodID (clCls, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
        jstring name = env->NewStringUTF ("com.madcataudiolab.madcatotr.MadCatEq");
        auto local = (jclass) env->CallObjectMethod (cl, load, name);
        if (env->ExceptionCheck()) { env->ExceptionClear(); local = nullptr; }
        if (local != nullptr) cls = (jclass) env->NewGlobalRef (local);
        env->DeleteLocalRef (name);
        env->DeleteLocalRef (clCls);
        env->DeleteLocalRef (ctxCls);
        if (cl != nullptr) env->DeleteLocalRef (cl);
        if (local != nullptr) env->DeleteLocalRef (local);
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
    static jmethodID m = env->GetStaticMethodID (cls, "apply", "(Landroid/content/Context;ZF[F[F)V");
    env->CallStaticVoidMethod (cls, m, juce::getAppContext().get(), (jboolean) on, (jfloat) (p.preamp + extraPreampDb), jf, jg);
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
    static jmethodID m = env->GetStaticMethodID (cls, "status", "(Landroid/content/Context;)Ljava/lang/String;");
    auto js = (jstring) env->CallStaticObjectMethod (cls, m, juce::getAppContext().get());
    clear (env);
    if (js == nullptr) return s;
    const auto str = juce::juceString (js);
    env->DeleteLocalRef (js);
    juce::StringArray parts;
    parts.addTokens (str, ";", {});
    s.running = parts[0] == "1";
    s.sessions = parts[1].getIntValue();
    s.global = parts[2] == "1";
    s.error = parts.size() > 3 ? parts[3] : juce::String();
    return s;
}

void setGlobalMode (bool global)
{
    auto* env = juce::getEnv();
    auto cls = eqClass (env);
    if (cls == nullptr) return;
    static jmethodID m = env->GetStaticMethodID (cls, "setGlobalMode", "(Landroid/content/Context;Z)V");
    env->CallStaticVoidMethod (cls, m, juce::getAppContext().get(), (jboolean) global);
    clear (env);
}
#else
bool supported() { return false; }
void apply (bool, const eq::Preset&, double) {}
Status status() { return {}; }
void setGlobalMode (bool) {}
#endif
}
