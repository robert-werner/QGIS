// Simple test program to check for OpenGL compute shader support
#include <QtCore/QCoreApplication>
#include <QtOpenGL/QGLContext>
#include <QtOpenGL/QGLFunctions>

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    QGLContext context;
    if (!context.create())
        return 1;

    if (!context.makeCurrent())
        return 1;

    QGLFunctions *gl = context.functions();

    // Check for OpenGL compute shader support
    // We need at least OpenGL 4.3 or GL_ARB_compute_shader
    const char *version = reinterpret_cast<const char*>(gl->glGetString(GL_VERSION));
    const char *extensions = reinterpret_cast<const char*>(gl->glGetString(GL_EXTENSIONS));

    bool hasComputeShaders = false;

    // Check version (4.3+ has compute shaders built-in)
    if (version && version[0] >= '4' && version[0] <= '9') {
        if (version[0] > '4' || (version[0] == '4' && version[2] >= '3')) {
            hasComputeShaders = true;
        }
    }

    // Check extensions if version check fails
    if (!hasComputeShaders && extensions) {
        if (strstr(extensions, "GL_ARB_compute_shader") != nullptr) {
            hasComputeShaders = true;
        }
    }

    return hasComputeShaders ? 0 : 1;
}
