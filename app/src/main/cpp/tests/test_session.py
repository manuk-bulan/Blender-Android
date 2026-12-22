"""Builds and runs test_session.cpp. Usage, in a Visual Studio x64 prompt: python test_session.py <empty work folder>"""
import pathlib, subprocess, sys

work = pathlib.Path(sys.argv[1])
COMMON = "#pragma once\n#include <stdint.h>\n#include <stddef.h>\n"
FILES = {
    "EGL/egl.h": COMMON + """struct ANativeWindow;
typedef void *EGLDisplay, *EGLConfig, *EGLSurface, *EGLContext;
typedef int EGLint; typedef unsigned EGLBoolean;
#define EGL_NO_SURFACE ((EGLSurface)0)
#define EGL_NO_CONTEXT ((EGLContext)0)
enum { EGL_TRUE = 1, EGL_NONE = 0x3038, EGL_WIDTH = 0x3057, EGL_HEIGHT = 0x3056, EGL_DRAW = 0x3059 };
EGLSurface eglCreateWindowSurface(EGLDisplay, EGLConfig, ANativeWindow *, const EGLint *);
EGLSurface eglCreatePbufferSurface(EGLDisplay, EGLConfig, const EGLint *);
EGLBoolean eglMakeCurrent(EGLDisplay, EGLSurface, EGLSurface, EGLContext);
EGLBoolean eglSwapBuffers(EGLDisplay, EGLSurface);
EGLBoolean eglDestroySurface(EGLDisplay, EGLSurface);
EGLSurface eglGetCurrentSurface(EGLint);
EGLContext eglGetCurrentContext();
EGLBoolean eglSwapInterval(EGLDisplay, EGLint);
EGLint eglGetError();
""",
    "GLES3/gl3.h": COMMON + """typedef struct FakeSync *GLsync;
enum { GL_SYNC_GPU_COMMANDS_COMPLETE = 0x9117 };
#define GL_TIMEOUT_IGNORED 0xFFFFFFFFFFFFFFFFull
GLsync glFenceSync(unsigned, unsigned); void glDeleteSync(GLsync); void glFlush(); void glFinish();
void glWaitSync(GLsync, unsigned, unsigned long long);
""",
    "android/log.h": "#pragma once\nenum { ANDROID_LOG_INFO };\ninline int __android_log_print(int, const char *, const char *, ...) { return 0; }\n",
    "android/input.h": "#pragma once\nstruct AInputEvent;\n",
    "android/looper.h": COMMON + """struct ALooper;
enum { ALOOPER_POLL_CALLBACK = -2, ALOOPER_EVENT_INPUT = 1 };
int ALooper_addFd(ALooper *, int, int, int, int (*)(int, int, void *), void *);
int ALooper_pollOnce(int, int *, int *, void **);
""",
    "jni.h": COMMON + """typedef struct _jobject *jobject; typedef jobject jclass; typedef int64_t jlong;
enum { JNI_OK = 0 };
struct JNINativeMethod { const char *name, *signature; void *fnPtr; };
struct JNIEnv {
  jclass GetObjectClass(jobject) { return nullptr; }
  int RegisterNatives(jclass, const JNINativeMethod *, int) { return JNI_OK; }
  void DeleteLocalRef(jobject) {}
  void ExceptionClear() {}
};
""",
    "android/native_activity.h": "#pragma once\n#include <jni.h>\nstruct ANativeWindow;\nstruct ANativeActivity { JNIEnv *env; jobject clazz; void *instance; };\n",
    "android/native_window_jni.h": "#pragma once\n#include <jni.h>\nstruct ANativeWindow;\nANativeWindow *ANativeWindow_fromSurface(JNIEnv *, jobject);\nvoid ANativeWindow_release(ANativeWindow *);\n",
    "dlfcn.h": "#pragma once\nvoid *dlsym(void *, const char *);\n",
    "pthread.h": "#pragma once\ntypedef int pthread_mutex_t;\n#define PTHREAD_MUTEX_INITIALIZER 0\ninline void pthread_mutex_lock(int *) {}\ninline void pthread_mutex_unlock(int *) {}\n",
    "signal.h": "#pragma once\nenum { SIGKILL = 9 };\nint kill(int, int);\n",
    "sys/eventfd.h": "#pragma once\nenum { EFD_NONBLOCK = 1, EFD_CLOEXEC = 2 };\nint eventfd(unsigned, int);\n",
    "unistd.h": COMMON + "typedef long long ssize_t;\nint getpid();\nssize_t read(int, void *, size_t);\nssize_t write(int, const void *, size_t);\n",
}
for name, text in FILES.items():
    path = work / "include" / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text)
exe = work / "test_session.exe"
source = pathlib.Path(__file__).with_name("test_session.cpp")
subprocess.run(["cl", "/nologo", "/std:c++20", "/EHsc", "/O1", "/w", "/I" + str(work / "include"), str(source),
                "/Fo" + str(work / "t.obj"), "/Fe" + str(exe)], check=True)
sys.exit(subprocess.run([str(exe)]).returncode)
