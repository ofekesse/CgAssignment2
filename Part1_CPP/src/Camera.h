#pragma once

#define GLM_ENABLE_EXPERIMENTAL

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/rotate_vector.hpp>
#include <glm/gtx/vector_angle.hpp>

#include <Debugger.h>
#include <Shader.h>

class Camera
{
    private:
        // View and Projection
        glm::mat4 m_View = glm::mat4(1.0f);
        glm::mat4 m_Projection = glm::mat4(1.0f);

        // View matrix paramters
        glm::vec3 m_Position = glm::vec3(0.0f, 0.0f, 0.0f);
        glm::vec3 m_Orientation = glm::vec3(0.0f, 0.0f, -1.0f);
        glm::vec3 m_Up = glm::vec3(0.0f, 1.0f, 0.0f);

        // Projection matrix parameters
        float m_Near = 0.1f; 
        float m_Far = 100.0f;
        int m_Width;
        int m_Height;

        // Orthographic Projection parameters
        float m_Left = -1.0f;
        float m_Right = 1.0f;
        float m_Bottom = -1.0f; 
        float m_Top = 1.0f;

        // Ray tracing screen parameters (in 3D scene units): the screen is a rectangle that is
        // orthogonal to m_Orientation, aligned with m_Up and centered m_ScreenDistance in front of the camera
        float m_ScreenDistance = 1.0f;
        float m_ScreenWidth = 2.0f;
        float m_ScreenHeight = 2.0f;
    public:
        // Prevent the camera from jumping around when first clicking left click
        double m_OldMouseX = 0.0;
        double m_OldMouseY = 0.0;
        double m_NewMouseX = 0.0;
        double m_NewMouseY = 0.0;
    public:
        Camera(int width, int height)
            : m_Width(width), m_Height(height) {};

        // Update Projection matrix for Orthographic mode
        void SetOrthographic(float nearPlane, float farPlane);

        // Define the camera and the screen for ray tracing (position, view direction "Vto", "Vup",
        // distance from the camera to the screen and the screen size in the 3D scene)
        void SetRayTracingView(const glm::vec3& position, const glm::vec3& forward, const glm::vec3& up,
                               float screenDistance, float screenWidth, float screenHeight);

        // Direction (normalized) of the ray from the camera through the center of pixel (px, py)
        // of an image that is imageWidth x imageHeight pixels (py = 0 is the top row)
        glm::vec3 GetPixelRayDirection(int px, int py, int imageWidth, int imageHeight) const;

        // Same as GetPixelRayDirection but for any (fractional) position inside the image, in pixel units:
        // x = px + 0.5, y = py + 0.5 is the center of pixel (px, py). Used for several rays per pixel
        glm::vec3 GetRayDirection(float x, float y, int imageWidth, int imageHeight) const;

        // Handle camera inputs
        void EnableInputs(GLFWwindow* window);

        inline glm::mat4 GetViewMatrix() const { return m_View; }
        inline glm::mat4 GetProjectionMatrix() const { return m_Projection; }
        inline glm::vec3 GetPosition() const { return m_Position; }
        inline float GetScreenWidth() const { return m_ScreenWidth; }
        inline float GetScreenHeight() const { return m_ScreenHeight; }
};