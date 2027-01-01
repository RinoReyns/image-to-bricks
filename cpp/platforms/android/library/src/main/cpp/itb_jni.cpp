// The JNI side of the Kotlin class `NativeBridge`: two functions that hand the strings to the C interface (itb_capi.h)
// and back. The C interface keeps its result strings per thread until the thread's next call, so `NativeBridge.build`
// and `NativeBridge.lastError` must run on the same thread (`ImageToBricks` does that).

#include <jni.h>

#include "itb/capi/itb_capi.h"

namespace {

/// A Java string as UTF-8 text for the length of one call (released at the end of the scope).
class Utf8Text {
public:
    Utf8Text(JNIEnv* environment, jstring text) : environment_(environment), text_(text) {
        if (text != nullptr) {
            characters_ = environment->GetStringUTFChars(text, nullptr);
        }
    }
    Utf8Text(const Utf8Text&) = delete;
    Utf8Text& operator=(const Utf8Text&) = delete;
    Utf8Text(Utf8Text&&) = delete;
    Utf8Text& operator=(Utf8Text&&) = delete;
    ~Utf8Text() {
        if (characters_ != nullptr) {
            environment_->ReleaseStringUTFChars(text_, characters_);
        }
    }

    /// @return the text, or nullptr for a null Java string (the C interface treats both the same way).
    [[nodiscard]] const char* c_str() const {
        return characters_;
    }

private:
    JNIEnv* environment_;
    jstring text_;
    const char* characters_ = nullptr;
};

/// @return a Java string of the text, or null for a null pointer.
jstring java_string_of(JNIEnv* environment, const char* text) {
    return text == nullptr ? nullptr : environment->NewStringUTF(text);
}

}  // namespace

// NOLINTBEGIN(bugprone-easily-swappable-parameters, readability-identifier-naming): JNI fixes names and parameters
extern "C" JNIEXPORT jstring JNICALL Java_com_rinoreyns_imagetobricks_NativeBridge_build(
    JNIEnv* environment, jobject /*bridge*/, jstring glb_path, jstring options_json, jstring out_dir) {
    const Utf8Text glb(environment, glb_path);
    const Utf8Text options(environment, options_json);
    const Utf8Text folder(environment, out_dir);
    return java_string_of(environment, itb_build(glb.c_str(), options.c_str(), folder.c_str()));
}

extern "C" JNIEXPORT jstring JNICALL Java_com_rinoreyns_imagetobricks_NativeBridge_lastError(JNIEnv* environment,
                                                                                             jobject /*bridge*/) {
    return java_string_of(environment, itb_last_error());
}
// NOLINTEND(bugprone-easily-swappable-parameters, readability-identifier-naming): the end of the JNI functions
