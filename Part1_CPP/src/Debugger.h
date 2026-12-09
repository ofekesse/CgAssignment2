#pragma once

#include <glad/glad.h>

#include <iostream>

// #define ASSERT(x) if (!(x)) __debugbreak();

// The macros are wrapped in "do { ... } while (0)" so they act as a single statement,
// e.g. inside an "if" without braces. Because of that, "x" can't declare a variable
// that is used later: write "int id; GLCall(id = glCreateShader(...));" instead.

#if defined(_WIN32) || defined(_WIN64)
#include <intrin.h> // For __debugbreak() on Windows
#define ASSERT(x) do { if (!(x)) __debugbreak(); } while (0)
#elif defined(__APPLE__) || defined(__MACH__)
#include <signal.h> // For raising SIGTRAP on macOS
#include <unistd.h>
#define ASSERT(x) do { if (!(x)) raise(SIGTRAP); } while (0)
#else
#include <signal.h> // For other Unix-like systems
#define ASSERT(x) do { if (!(x)) raise(SIGTRAP); } while (0)
#endif

#define GLCall(x) do {\
    GLClearError();\
    x;\
    ASSERT(GLLogCall(#x, __FILE__, __LINE__));\
} while (0)

void GLClearError();
bool GLLogCall(const char* function, const char* file, int line);