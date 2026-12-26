#include "AUi.hpp"
#include "AndroidApp.hpp"
#include <Mlib/Os/Android/JNIHelper.h>
#include <Mlib/Os/Android/NDKHelper.h>
#include <Mlib/Os/Os.hpp>
#include <Mlib/Os/Set_Thread_Name_Native.hpp>
#include <fstream>
#include <sstream>

using namespace Mlib;

inline android_app& App() {
    return AndroidApp::App();
}

void AUi::ShowMessage(
    const std::string& title,
    const std::string& message)
{
    // LOGI("Title: %s, Message: %s", title.c_str(), message.c_str());
    JNIEnv* jni = ndk_helper::JNIHelper::GetInstance()->AttachCurrentThread();

    // Default class retrieval
    jclass clazz = jni->GetObjectClass(App().activity->clazz);
    jmethodID methodID = jni->GetMethodID(clazz, "showMessage", "(Ljava/lang/String;Ljava/lang/String;)V");
    jni->CallVoidMethod(
        App().activity->clazz,
        methodID,
        jni->NewStringUTF(title.c_str()),
        jni->NewStringUTF(message.c_str()));
}

void AUi::RequestReadExternalStoragePermission() {
    JNIEnv* jni = ndk_helper::JNIHelper::GetInstance()->AttachCurrentThread();

    // Default class retrieval
    jclass clazz = jni->GetObjectClass(App().activity->clazz);
    jmethodID methodID = jni->GetMethodID(clazz, "requestReadExternalStoragePermission", "()V");
    jni->CallVoidMethod(
        App().activity->clazz,
        methodID);
}

std::unique_ptr<std::istream> AUi::OpenFile(
    const Utf8Path& filename,
    std::ios_base::openmode mode,
    FileStorageLocationTypes storage_types)
{
    std::vector<std::byte> buffer = ndk_helper::JNIHelper::GetInstance()->ReadFile(
        filename.lexically_normal().c_str(),
        storage_types);
    return std::make_unique<std::istringstream>(
        std::string((char*)buffer.data(), buffer.size()));
}

std::vector<std::byte> AUi::ReadFile(
    const Utf8Path& filename,
    FileStorageLocationTypes storage_types)
{
    return ndk_helper::JNIHelper::GetInstance()->ReadFile(filename.lexically_normal().c_str(), storage_types);
}

bool AUi::PathExists(
    const Utf8Path& path,
    FileStorageLocationTypes storage_types)
{
    return ndk_helper::JNIHelper::GetInstance()->PathExists(path.lexically_normal().c_str(), storage_types);
}

ndk_helper::DirectoryIterator AUi::ListDir(const Utf8Path& dirname) {
    return ndk_helper::JNIHelper::GetInstance()->ListDir(dirname.lexically_normal().c_str());
}

std::string AUi::GetFilesDir(FileStorageLocationTypes storage_type) {
    return ndk_helper::JNIHelper::GetInstance()->GetFilesDir(storage_type);
}

// From: https://stackoverflow.com/questions/12702868/how-to-force-landscape-mode-with-ndk-using-pure-c-codes
void AUi::SetRequestedScreenOrientation(ScreenOrientation orientation) {
    JNIEnv* jni = ndk_helper::JNIHelper::GetInstance()->AttachCurrentThread();
    jclass clazz = jni->GetObjectClass(App().activity->clazz);
    jmethodID methodID = jni->GetMethodID(clazz, "setRequestedOrientation", "(I)V");
    jni->CallVoidMethod(App().activity->clazz, methodID, (int)orientation);
}

std::string AUi::GetFlavor() {
    JNIEnv* jni = ndk_helper::JNIHelper::GetInstance()->AttachCurrentThread();
    jclass clazz = jni->GetObjectClass(App().activity->clazz);
    jmethodID methodID = jni->GetMethodID(clazz, "flavor", "()Ljava/lang/String;");
    auto flavorJstring = (jstring)jni->CallObjectMethod(App().activity->clazz, methodID);
    const char* flavorUtf = jni->GetStringUTFChars(flavorJstring, nullptr);
    auto result = std::string{flavorUtf};
    jni->ReleaseStringUTFChars(flavorJstring, flavorUtf);
    jni->DeleteLocalRef(flavorJstring);
    return result;
}

void AUi::SetThreadName(const std::string& name) {
    // From: https://stackoverflow.com/questions/50327631/android-ndk-setting-a-name-for-a-c-thread
    ndk_helper::JNIHelper::GetInstance()->AttachCurrentThread();
    Mlib::set_thread_name_native(name);
}
