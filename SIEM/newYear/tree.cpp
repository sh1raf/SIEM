#include <GLFW/glfw3.h>
#include <GL/glut.h>
#include <cmath>
#include <vector>
#include <string>

using namespace std;

const int windowWidth = 800;
const int windowHeight = 600;

struct Light
{
    float x;
    float y;
    float r;
    float g;
    float b;
    float timeOffset;
};

float animationTime = 0.0f;
std::vector<Light> lights;

void initLights()
{
    lights.clear();

    float startY = -0.5f;
    float tierHeight = 0.25f;
    
    for (int tier = 0; tier < 6; tier++)
    {
        float y = startY + tier * tierHeight * 0.8f;
        float width = 0.7f - tier * 0.1f;

        float lightY = y - tierHeight * 0.3f;

        int lightsPerTier = 14 - tier * 2;
        
        for (int i = 0; i < lightsPerTier; i++)
        {
            Light light;

            float t = static_cast<float>(i) / (lightsPerTier - 1);
            light.x = -width/2 + t * width;
            light.y = lightY;

            light.r = static_cast<float>(rand()) / RAND_MAX;
            light.g = static_cast<float>(rand()) / RAND_MAX;
            light.b = static_cast<float>(rand()) / RAND_MAX;
            
            light.timeOffset = static_cast<float>(tier * 3 + i) * 0.7f;
            lights.push_back(light);
        }
    }
}

void drawTriangle(float x, float y, float width, float height)
{
    glBegin(GL_TRIANGLES);
    glColor3f(0.0f, 0.5f, 0.0f);
    glVertex2f(x, y);
    glVertex2f(x - width/2, y - height);
    glVertex2f(x + width/2, y - height);
    glEnd();
}

void drawRectangle(float x, float y, float width, float height)
{
    glBegin(GL_QUADS);
    glColor3f(0.55f, 0.27f, 0.07f);
    glVertex2f(x - width/2, y);
    glVertex2f(x + width/2, y);
    glVertex2f(x + width/2, y - height);
    glVertex2f(x - width/2, y - height);
    glEnd();
}

void drawStar(float x, float y, float size)
{
    glBegin(GL_TRIANGLE_FAN);
    glColor3f(1.0f, 1.0f, 0.0f);
    glVertex2f(x, y + size);
    
    for (int i = 0; i <= 10; i++)
    {
        float angle = i * M_PI / 5.0f;
        float radius = (i % 2 == 0) ? size : size * 0.4f;
        glVertex2f(x + sin(angle) * radius, y + cos(angle) * radius);
    }
    glEnd();
}

void drawLight(float x, float y, float r, float g, float b, float time, float timeOffset)
{
    float pulse = sin((time + timeOffset) * 5.0f) * 0.5f + 0.5f;
    float brightness = 0.5f + pulse * 0.5f;
    
    glBegin(GL_TRIANGLE_FAN);
    glColor3f(r * brightness, g * brightness, b * brightness);
    glVertex2f(x, y);
    
    for (int i = 0; i <= 32; i++)
    {
        float angle = i * 2.0f * M_PI / 32.0f;
        glVertex2f(x + cos(angle) * 0.02f, y + sin(angle) * 0.02f);
    }
    glEnd();
}

void drawTree()
{
    glClear(GL_COLOR_BUFFER_BIT);
    
    drawRectangle(0.0f, -0.5f, 0.05f, 0.15f);
    
    float startY = -0.35f;
    float tierHeight = 0.25f;
    
    for (int i = 0; i < 6; i++)
    {
        float y = startY + i * tierHeight * 0.8f;
        float width = 0.8f - i * 0.1f;
        float height = tierHeight;
        drawTriangle(0.0f, y, width, height);
    }
    
    drawStar(0.0f, 0.64f, 0.05f);
    
    for (const auto& light : lights)
    {
        drawLight(light.x, light.y, light.r, light.g, light.b, animationTime, light.timeOffset);
    }
    
    glColor3f(1.0f, 1.0f, 1.0f);
    glRasterPos2f(-0.25f, -0.8f);
    std::string text = "HAPPY NEW YEAR!";
    for (char c : text)
    {
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, c);
    }
}

void framebufferSizeCallback(GLFWwindow* window, int width, int height)
{
    glViewport(0, 0, width, height);
}


int main(int argc, char** argv)
{
    glutInit(&argc, argv);
    
    if (!glfwInit())
    {
        return -1;
    }
    
    GLFWwindow* window = glfwCreateWindow(windowWidth, windowHeight, "Новогодняя ёлочка", NULL, NULL);
    if (!window)
    {
        glfwTerminate();
        return -1;
    }
    
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    
    initLights();
    
    while (!glfwWindowShouldClose(window))
    {
        animationTime += 0.01f;
        
        drawTree();
        
        glfwSwapBuffers(window);
        glfwPollEvents();
    }
    
    glfwTerminate();
    return 0;
}