#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <stb/stb_image_write.h>

#include <Debugger.h>
#include <VertexBuffer.h>
#include <VertexBufferLayout.h>
#include <IndexBuffer.h>
#include <VertexArray.h>
#include <Shader.h>
#include <Texture.h>

#include <FFTBonus.h>
#include <RayTracer.h>
#include <Scene.h>

#include <iostream>
#include <string>
#include <vector>

/* Full screen quad that shows the rendered image */
static float quadVertices[] = {
    // positions          // colors            // texCoords
    -1.0f, -1.0f, 0.0f,   1.0f, 1.0f, 1.0f,    0.0f, 0.0f,
     1.0f, -1.0f, 0.0f,   1.0f, 1.0f, 1.0f,    1.0f, 0.0f,
     1.0f,  1.0f, 0.0f,   1.0f, 1.0f, 1.0f,    1.0f, 1.0f,
    -1.0f,  1.0f, 0.0f,   1.0f, 1.0f, 1.0f,    0.0f, 1.0f,
};
static unsigned int quadIndices[] = { 0, 1, 2, 2, 3, 0 };

static std::string BaseName(const std::string& path)
{
    size_t slash = path.find_last_of("/\\");
    std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
    size_t dot = name.find_last_of('.');
    return dot == std::string::npos ? name : name.substr(0, dot);
}

/* Shows a PNG file in an OpenGL window until it is closed */
static void ShowImage(const std::string& pngPath, int width, int height, const std::string& title)
{
    GLFWwindow* window = glfwCreateWindow(width, height, title.c_str(), NULL, NULL);
    if (!window)
    {
        std::cerr << "Warning: could not create a window, skipping display" << std::endl;
        return;
    }
    glfwMakeContextCurrent(window);
    if (!gladLoadGL())
    {
        std::cerr << "Warning: failed to load OpenGL functions with GLAD" << std::endl;
        glfwDestroyWindow(window);
        return;
    }
    glfwSwapInterval(1);

    {
        GLCall(glEnable(GL_BLEND));
        GLCall(glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA));

        VertexArray va;
        VertexBuffer vb(quadVertices, sizeof(quadVertices));
        IndexBuffer ib(quadIndices, sizeof(quadIndices));
        VertexBufferLayout layout;
        layout.Push<float>(3);
        layout.Push<float>(3);
        layout.Push<float>(2);
        va.AddBuffer(vb, layout);

        Texture texture(pngPath);
        texture.Bind();
        Shader shader("res/shaders/basic.shader");
        shader.Bind();
        glm::vec4 white(1.0f);
        glm::mat4 identity(1.0f);
        shader.SetUniform4f("u_Color", white);
        shader.SetUniformMat4f("u_MVP", identity);
        shader.SetUniform1i("u_Texture", 0);

        while (!glfwWindowShouldClose(window))
        {
            GLCall(glClearColor(0.0f, 0.0f, 0.0f, 1.0f));
            GLCall(glClear(GL_COLOR_BUFFER_BIT));
            va.Bind();
            ib.Bind();
            GLCall(glDrawElements(GL_TRIANGLES, ib.GetCount(), GL_UNSIGNED_INT, nullptr));
            glfwSwapBuffers(window);
            glfwPollEvents();
        }
    }
    glfwDestroyWindow(window);
}

int main(int argc, char* argv[])
{
    std::vector<std::string> scenes;
    bool showWindow = true;
    int width = 1000;  // same size as the reference images
    int samples = 1;               // k x k rays per pixel (1 = a single ray through the pixel center)
    float checkerScale = -1.0f;    // checkerboard square size, < 0 keeps the default (0.5)

    bool fftBonus = false;
    FFTBonusOptions fftOptions;

    for (int i = 1; i < argc; ++i)
    {
        std::string a = argv[i];
        if (a == "--fft-bonus") { fftBonus = true; continue; }
        if (a == "--fft-analysis" && i + 1 < argc) { fftOptions.analysisFactor = std::stoi(argv[++i]); continue; }
        if (a == "--fft-energy" && i + 1 < argc) { fftOptions.energyFraction = std::stod(argv[++i]); continue; }
        if (a == "--fft-cutoff" && i + 1 < argc) { fftOptions.cutoff = std::stod(argv[++i]); continue; }
        if (a == "--no-window") showWindow = false;
        else if (a == "--width" && i + 1 < argc) width = std::stoi(argv[++i]);
        else if (a == "--samples" && i + 1 < argc) samples = std::stoi(argv[++i]);
        else if (a == "--checker-scale" && i + 1 < argc) checkerScale = std::stof(argv[++i]);
        else scenes.push_back(a);
    }
    if (fftBonus)
    {
        // The experiment has its own defaults for the image width and the checkerboard size
        if (width != 1000) fftOptions.width = width;
        if (checkerScale > 0.0f) fftOptions.checkerScale = checkerScale;
        return RunFFTBonus(scenes.empty() ? "../scenes/scene_checkerboard.txt" : scenes[0], fftOptions);
    }
    if (scenes.empty())
    {
        std::cout << "Usage: " << argv[0] << " [--no-window] [--width N] [--samples K] [--checker-scale S] scene1.txt [scene2.txt ...]\n"
                  << "       " << argv[0] << " --fft-bonus [--width N] [--checker-scale S] [--fft-analysis A] [--fft-energy E] [--fft-cutoff F] [scene.txt]\n"
                  << "Each scene is rendered to <scene name>.png in the current directory." << std::endl;
        return 1;
    }

    bool glReady = false;
    int status = 0;
    for (const std::string& path : scenes)
    {
        Scene scene;
        if (!scene.Load(path)) { status = 1; continue; }
        if (checkerScale > 0.0f) scene.SetCheckerScale(checkerScale);

        // Image keeps the aspect ratio of the screen defined in the scene file
        int height = int(width * scene.camera.GetScreenHeight() / scene.camera.GetScreenWidth() + 0.5f);
        std::vector<uint8_t> rgb;
        std::cout << "Rendering " << path << " (" << width << "x" << height << ")..." << std::flush;
        RayTracer(scene).Render(width, height, rgb, samples);

        std::string out = BaseName(path) + ".png";
        if (!stbi_write_png(out.c_str(), width, height, 3, rgb.data(), width * 3))
        {
            std::cerr << "\nError: failed to write " << out << std::endl;
            status = 1;
            continue;
        }
        std::cout << " saved " << out << std::endl;

        if (showWindow)
        {
            if (!glReady)
            {
                if (!glfwInit()) { std::cerr << "Warning: GLFW init failed, no window" << std::endl; showWindow = false; continue; }
                glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
                glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
                glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
                glReady = true;
            }
            ShowImage(out, width, height, path);
        }
    }
    if (glReady) glfwTerminate();
    return status;
}
