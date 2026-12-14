#include "Camera.h"

void Camera::SetOrthographic(float nearPlane, float farPlane)
{
    m_Near = nearPlane;
    m_Far = farPlane;

    // Rest Projection and View matrices
    m_Projection = glm::ortho(m_Left, m_Right, m_Bottom, m_Top, nearPlane, farPlane);
    m_View = glm::lookAt(m_Position, m_Position + m_Orientation, m_Up);
}

void Camera::SetRayTracingView(const glm::vec3& position, const glm::vec3& forward, const glm::vec3& up,
                               float screenDistance, float screenWidth, float screenHeight)
{
    m_Position = position;
    m_Orientation = glm::normalize(forward);
    m_Up = glm::normalize(up);
    m_ScreenDistance = screenDistance;
    m_ScreenWidth = screenWidth;
    m_ScreenHeight = screenHeight;
    m_View = glm::lookAt(m_Position, m_Position + m_Orientation, m_Up);
}

glm::vec3 Camera::GetPixelRayDirection(int px, int py, int imageWidth, int imageHeight) const
{
    return GetRayDirection(px + 0.5f, py + 0.5f, imageWidth, imageHeight);
}

glm::vec3 Camera::GetRayDirection(float x, float y, int imageWidth, int imageHeight) const
{
    // Orthonormal camera basis: "up" is made orthogonal to the view direction (Vto)
    glm::vec3 right = glm::normalize(glm::cross(m_Orientation, m_Up));
    glm::vec3 up = glm::cross(right, m_Orientation);

    // Point on the screen, measured from the screen center
    float sx = (x / imageWidth - 0.5f) * m_ScreenWidth;
    float sy = (0.5f - y / imageHeight) * m_ScreenHeight;

    // Screen center = position + distance * Vto, the ray goes from the camera through the point
    glm::vec3 target = m_Position + m_ScreenDistance * m_Orientation + sx * right + sy * up;
    return glm::normalize(target - m_Position);
}

/////////////////////
// Input Callbacks //
/////////////////////

void KeyCallback(GLFWwindow* window, int key, int scanCode, int action, int mods)
{
    Camera* camera = (Camera*) glfwGetWindowUserPointer(window);
    if (!camera) {
        std::cout << "Warning: Camera wasn't set as the Window User Pointer! KeyCallback is skipped" << std::endl;
        return;
    }

    if (action == GLFW_PRESS || action == GLFW_REPEAT)
    {
        switch (key)
        {
            case GLFW_KEY_UP:
                std::cout << "UP Pressed" << std::endl;
                break;
            case GLFW_KEY_DOWN:
                std::cout << "DOWN Pressed" << std::endl;
                break;
            case GLFW_KEY_LEFT:
                std::cout << "LEFT Pressed" << std::endl;
                break;
            case GLFW_KEY_RIGHT:
                std::cout << "RIGHT Pressed" << std::endl;
                break;
            default:
                break;
        }
    }
}

void MouseButtonCallback(GLFWwindow* window, int button, int action, int mods)
{
    if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS)
    {
        std::cout << "MOUSE LEFT Click" << std::endl;
    }
    else if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS)
    {
        std::cout << "MOUSE RIGHT Click" << std::endl;
    }
}

void CursorPosCallback(GLFWwindow* window, double currMouseX, double currMouseY)
{
    Camera* camera = (Camera*) glfwGetWindowUserPointer(window);
    if (!camera) {
        std::cout << "Warning: Camera wasn't set as the Window User Pointer! CursorPosCallback is skipped" << std::endl;
        return;
    }

    camera->m_NewMouseX = camera->m_OldMouseX - currMouseX;
    camera->m_NewMouseY = camera->m_OldMouseY - currMouseY;
    camera->m_OldMouseX = currMouseX;
    camera->m_OldMouseY = currMouseY;

    if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS)
    {
        std::cout << "MOUSE LEFT Motion" << std::endl;
    }
    else if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS)
    {
        std::cout << "MOUSE RIGHT Motion" << std::endl;
    }
}

void ScrollCallback(GLFWwindow* window, double scrollOffsetX, double scrollOffsetY)
{
    Camera* camera = (Camera*) glfwGetWindowUserPointer(window);
    if (!camera) {
        std::cout << "Warning: Camera wasn't set as the Window User Pointer! ScrollCallback is skipped" << std::endl;
        return;
    }

    std::cout << "SCROLL Motion" << std::endl;
}

void Camera::EnableInputs(GLFWwindow* window)
{
    // Set camera as the user pointer for the window
    glfwSetWindowUserPointer(window, this);

    // Callbacks are passed without casts, so the compiler checks they match the signatures GLFW expects

    // Handle key inputs
    glfwSetKeyCallback(window, KeyCallback);

    // Handle cursor buttons
    glfwSetMouseButtonCallback(window, MouseButtonCallback);

    // Handle cursor position and inputs on motion
    glfwSetCursorPosCallback(window, CursorPosCallback);

    // Handle scroll inputs
    glfwSetScrollCallback(window, ScrollCallback);
}