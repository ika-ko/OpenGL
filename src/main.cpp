#include "../include/glad/glad.h"
#include "../include/GLFW/glfw3.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <vector>

float lastX = 400.0f, lastY = 300.0f;   
bool firstMouse = true;

struct Shape {
    glm::vec3 position;
    glm::vec3 rotationAxis;
    float rotationAngle;  
    glm::vec3 color;
};

struct Camera {
    glm::vec3 position = glm::vec3(0.0f, 0.0f, 5.0f);
    glm::vec3 front    = glm::vec3(0.0f, 0.0f, -1.0f);
    glm::vec3 up       = glm::vec3(0.0f, 1.0f, 0.0f);
    glm::vec3 worldUp  = glm::vec3(0.0f, 1.0f, 0.0f);
    glm::vec3 right    = glm::vec3(1.0f, 0.0f, 0.0f);

    float yaw   = -90.0f;
    float pitch = 0.0f;

    float speed       = 2.5f;  
    float sensitivity = 0.1f;    

    glm::mat4 getViewMatrix() {
        return glm::lookAt(position, position + front, up);
    }

    void updateVectors() {
        glm::vec3 f;
        f.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
        f.y = sin(glm::radians(pitch));
        f.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
        front = glm::normalize(f);

        right = glm::normalize(glm::cross(front, worldUp));
        up    = glm::normalize(glm::cross(right, front));
    }
};

void mouseCallback(GLFWwindow* window, double xpos, double ypos) {
    Camera* cam = (Camera*)glfwGetWindowUserPointer(window);

    if (firstMouse) {
        lastX = (float)xpos;
        lastY = (float)ypos;
        firstMouse = false;
    }

    float xoffset = (float)xpos - lastX;
    float yoffset = lastY - (float)ypos;   
    lastX = (float)xpos;
    lastY = (float)ypos;

    xoffset *= cam->sensitivity;
    yoffset *= cam->sensitivity;

    cam->yaw   += xoffset;
    cam->pitch += yoffset;

    if (cam->pitch >  89.0f) cam->pitch =  89.0f;
    if (cam->pitch < -89.0f) cam->pitch = -89.0f;

    cam->updateVectors();
}


void checkShaderCompile(unsigned int shader, const char* type) {
    int success;
    char infoLog[512];
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        glGetShaderInfoLog(shader, 512, NULL, infoLog);
        std::cerr << "ERROR: " << type << " shader compilation failed:\n"
                  << infoLog << std::endl;
    }
}

void checkProgramLink(unsigned int program) {
    int success;
    char infoLog[512];
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success) {
        glGetProgramInfoLog(program, 512, NULL, infoLog);
        std::cerr << "ERROR: shader program linking failed:\n"
                  << infoLog << std::endl;
    }
}
void windowResize(GLFWwindow* window,int w, int h){
    glViewport(0,0,w,h);
}

void processInput(GLFWwindow* window, Camera& cam, float deltaTime,
                  std::vector<Shape>& shapes, int& selectedIndex,
                  bool& tabWasPressed)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    // --- Camera (WASD) ---
    float velocity = cam.speed * deltaTime;
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) cam.position += cam.front * velocity;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) cam.position -= cam.front * velocity;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) cam.position -= cam.right * velocity;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) cam.position += cam.right * velocity;

   
    bool tabIsPressed = (glfwGetKey(window, GLFW_KEY_TAB) == GLFW_PRESS);
    if (tabIsPressed && !tabWasPressed) {
        selectedIndex = (selectedIndex + 1) % (int)shapes.size();
    }
    tabWasPressed = tabIsPressed;

    // --- Move selected shape (IJKL + U/O) ---
    if (shapes.empty()) return;
    float moveAmount = 2.0f * deltaTime;
    Shape& sel = shapes[selectedIndex];
    if (glfwGetKey(window, GLFW_KEY_J) == GLFW_PRESS) sel.position.x -= moveAmount;
    if (glfwGetKey(window, GLFW_KEY_L) == GLFW_PRESS) sel.position.x += moveAmount;
    if (glfwGetKey(window, GLFW_KEY_I) == GLFW_PRESS) sel.position.z -= moveAmount;
    if (glfwGetKey(window, GLFW_KEY_K) == GLFW_PRESS) sel.position.z += moveAmount;
    if (glfwGetKey(window, GLFW_KEY_U) == GLFW_PRESS) sel.position.y += moveAmount;
    if (glfwGetKey(window, GLFW_KEY_O) == GLFW_PRESS) sel.position.y -= moveAmount;
}

const char* vertexShaderSource = R"(
   #version 330 core
    layout (location = 0) in vec3 aPos;
    layout (location = 1) in vec3 aNormal;

    uniform mat4 model;
    uniform mat4 view;
    uniform mat4 projection;

    out vec3 FragPos;
    out vec3 Normal;

    void main() {
        FragPos = vec3(model * vec4(aPos, 1.0));
        Normal = mat3(transpose(inverse(model))) * aNormal;
        gl_Position = projection * view * vec4(FragPos, 1.0);
    }
)";

const char* fragmentShaderSource = R"(
    #version 330 core
    in vec3 FragPos;
    in vec3 Normal;

    out vec4 FragColor;

    uniform vec3 objectColor;
    uniform vec3 lightPos;
    uniform vec3 lightColor;
    uniform vec3 viewPos;

    void main() {
        // Ambient
        float ambientStrength = 0.15;
        vec3 ambient = ambientStrength * lightColor;

        // Diffuse
        vec3 norm = normalize(Normal);
        vec3 lightDir = normalize(lightPos - FragPos);
        float diff = max(dot(norm, lightDir), 0.0);
        vec3 diffuse = diff * lightColor;

        // Specular
        float specularStrength = 0.5;
        vec3 viewDir = normalize(viewPos - FragPos);
        vec3 reflectDir = reflect(-lightDir, norm);
        float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32.0);
        vec3 specular = specularStrength * spec * lightColor;

        vec3 result = (ambient + diffuse + specular) * objectColor;
        FragColor = vec4(result, 1.0);
    }
)";
const char* lightVertexSource = R"(
    #version 330 core
    layout (location = 0) in vec3 aPos;

    uniform mat4 model;
    uniform mat4 view;
    uniform mat4 projection;

    void main() {
        gl_Position = projection * view * model * vec4(aPos, 1.0);
    }
)";

const char* lightFragmentSource = R"(
    #version 330 core
    out vec4 FragColor;

    uniform vec3 lightColor;

    void main() {
        FragColor = vec4(lightColor, 1.0);
    }
)";

int main(){

    if (!glfwInit()){
        std::cerr<<"Failed to initialize GLFW\n";
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
    glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(800,600,"MY PROJECT",NULL,NULL);
    if(!window){
        std::cerr<<"Failed to initialize window\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD\n";
        glfwTerminate();
        return -1;
    }
    glEnable(GL_DEPTH_TEST);
    glViewport(0, 0, 800, 600);
    glfwSetFramebufferSizeCallback(window,windowResize);

    unsigned int vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource (vs,1,&vertexShaderSource,NULL);
    glCompileShader(vs);
    checkShaderCompile(vs,"VERTEX");

    unsigned int fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs,1,&fragmentShaderSource,NULL);
    glCompileShader(fs);
    checkShaderCompile(fs,"FRAGMENT");

    unsigned int shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram,vs);
    glAttachShader(shaderProgram,fs);
    glLinkProgram(shaderProgram);
    checkProgramLink(shaderProgram);

    //second shader program

    unsigned int lvs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(lvs, 1, &lightVertexSource, NULL);
    glCompileShader(lvs);
    checkShaderCompile(lvs, "LIGHT VERTEX");

    unsigned int lfs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(lfs, 1, &lightFragmentSource, NULL);
    glCompileShader(lfs);
    checkShaderCompile(lfs, "LIGHT FRAGMENT");

    unsigned int lightShaderProgram = glCreateProgram();
    glAttachShader(lightShaderProgram, lvs);
    glAttachShader(lightShaderProgram, lfs);
    glLinkProgram(lightShaderProgram);
    checkProgramLink(lightShaderProgram);

    int lightModelLoc = glGetUniformLocation(lightShaderProgram, "model");
    int lightViewLoc  = glGetUniformLocation(lightShaderProgram, "view");
    int lightProjLoc  = glGetUniformLocation(lightShaderProgram, "projection");
    int lightOnlyColorLoc = glGetUniformLocation(lightShaderProgram, "lightColor");

    glDeleteShader(lvs);
    glDeleteShader(lfs);

    int modelLoc = glGetUniformLocation(shaderProgram, "model");
    int viewLoc = glGetUniformLocation(shaderProgram, "view");
    int projLoc = glGetUniformLocation(shaderProgram, "projection");
    int colorLoc = glGetUniformLocation(shaderProgram, "objectColor");
    int lightPosLoc = glGetUniformLocation(shaderProgram, "lightPos");
    int lightColorLoc = glGetUniformLocation(shaderProgram, "lightColor");
    int viewPosLoc = glGetUniformLocation(shaderProgram, "viewPos");

    glDeleteShader(vs);
    glDeleteShader(fs);

    float vertices[] = {
    // positions          // normals
    // Back face (normal points -z)
    -0.5f, -0.5f, -0.5f,   0.0f,  0.0f, -1.0f,
     0.5f, -0.5f, -0.5f,   0.0f,  0.0f, -1.0f,
     0.5f,  0.5f, -0.5f,   0.0f,  0.0f, -1.0f,
     0.5f,  0.5f, -0.5f,   0.0f,  0.0f, -1.0f,
    -0.5f,  0.5f, -0.5f,   0.0f,  0.0f, -1.0f,
    -0.5f, -0.5f, -0.5f,   0.0f,  0.0f, -1.0f,

    // Front face (normal points +z)
    -0.5f, -0.5f,  0.5f,   0.0f,  0.0f,  1.0f,
     0.5f, -0.5f,  0.5f,   0.0f,  0.0f,  1.0f,
     0.5f,  0.5f,  0.5f,   0.0f,  0.0f,  1.0f,
     0.5f,  0.5f,  0.5f,   0.0f,  0.0f,  1.0f,
    -0.5f,  0.5f,  0.5f,   0.0f,  0.0f,  1.0f,
    -0.5f, -0.5f,  0.5f,   0.0f,  0.0f,  1.0f,

    // Left face (normal points -x)
    -0.5f,  0.5f,  0.5f,  -1.0f,  0.0f,  0.0f,
    -0.5f,  0.5f, -0.5f,  -1.0f,  0.0f,  0.0f,
    -0.5f, -0.5f, -0.5f,  -1.0f,  0.0f,  0.0f,
    -0.5f, -0.5f, -0.5f,  -1.0f,  0.0f,  0.0f,
    -0.5f, -0.5f,  0.5f,  -1.0f,  0.0f,  0.0f,
    -0.5f,  0.5f,  0.5f,  -1.0f,  0.0f,  0.0f,

    // Right face (normal points +x)
     0.5f,  0.5f,  0.5f,   1.0f,  0.0f,  0.0f,
     0.5f,  0.5f, -0.5f,   1.0f,  0.0f,  0.0f,
     0.5f, -0.5f, -0.5f,   1.0f,  0.0f,  0.0f,
     0.5f, -0.5f, -0.5f,   1.0f,  0.0f,  0.0f,
     0.5f, -0.5f,  0.5f,   1.0f,  0.0f,  0.0f,
     0.5f,  0.5f,  0.5f,   1.0f,  0.0f,  0.0f,

    // Bottom face (normal points -y)
    -0.5f, -0.5f, -0.5f,   0.0f, -1.0f,  0.0f,
     0.5f, -0.5f, -0.5f,   0.0f, -1.0f,  0.0f,
     0.5f, -0.5f,  0.5f,   0.0f, -1.0f,  0.0f,
     0.5f, -0.5f,  0.5f,   0.0f, -1.0f,  0.0f,
    -0.5f, -0.5f,  0.5f,   0.0f, -1.0f,  0.0f,
    -0.5f, -0.5f, -0.5f,   0.0f, -1.0f,  0.0f,

    // Top face (normal points +y)
    -0.5f,  0.5f, -0.5f,   0.0f,  1.0f,  0.0f,
     0.5f,  0.5f, -0.5f,   0.0f,  1.0f,  0.0f,
     0.5f,  0.5f,  0.5f,   0.0f,  1.0f,  0.0f,
     0.5f,  0.5f,  0.5f,   0.0f,  1.0f,  0.0f,
    -0.5f,  0.5f,  0.5f,   0.0f,  1.0f,  0.0f,
    -0.5f,  0.5f, -0.5f,   0.0f,  1.0f,  0.0f
};

std::vector<Shape> shapes;

shapes.push_back({
    glm::vec3(0.0f, 0.0f, 0.0f),       // position
    glm::vec3(0.0f, 1.0f, 0.0f),       // rotation axis (y)
    0.0f,                              // initial angle
    glm::vec3(1.0f, 0.3f, 0.3f)        // reddish
});

shapes.push_back({
    glm::vec3(2.0f, 0.0f, -1.0f),
    glm::vec3(1.0f, 0.0f, 0.0f),
    0.0f,
    glm::vec3(0.3f, 1.0f, 0.3f)        // greenish
});

shapes.push_back({
    glm::vec3(-2.0f, 1.0f, -2.0f),
    glm::vec3(0.0f, 0.0f, 1.0f),
    0.0f,
    glm::vec3(0.3f, 0.3f, 1.0f)        // blueish
});


    unsigned int VAO, VBO;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    // Attribute 0: position (3 floats, offset 0)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    // Attribute 1: normal (3 floats, offset 3 floats from start)
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);



Camera camera;
glfwSetWindowUserPointer(window, &camera);
glfwSetCursorPosCallback(window, mouseCallback);
glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

float lastFrame = 0.0f;
int selectedIndex = 0;
bool tabWasPressed = false;

while (!glfwWindowShouldClose(window)) {
    float currentFrame = (float)glfwGetTime();
    float deltaTime = currentFrame - lastFrame;
    lastFrame = currentFrame;

    processInput(window, camera, deltaTime, shapes, selectedIndex, tabWasPressed);

    glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glUseProgram(shaderProgram);

    glm::vec3 lightPos(2.0f, 3.0f, 2.0f);
    glm::vec3 lightColor(1.0f, 1.0f, 1.0f);

    glUniform3fv(lightPosLoc, 1, glm::value_ptr(lightPos));
    glUniform3fv(lightColorLoc, 1, glm::value_ptr(lightColor));
    glUniform3fv(viewPosLoc, 1, glm::value_ptr(camera.position));
    glm::mat4 view = camera.getViewMatrix();
    glm::mat4 projection = glm::perspective(
        glm::radians(45.0f), 800.0f / 600.0f, 0.1f, 100.0f);

    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(projLoc, 1, GL_FALSE, glm::value_ptr(projection));

    glBindVertexArray(VAO);

    for (size_t i = 0; i < shapes.size(); i++) {
        shapes[i].rotationAngle += deltaTime * (0.5f + 0.3f * i);

        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, shapes[i].position);
        model = glm::rotate(model, shapes[i].rotationAngle, shapes[i].rotationAxis);

        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
        glm::vec3 displayColor = shapes[i].color;
        if ((int)i == selectedIndex) {
            displayColor = glm::min(displayColor * 1.6f, glm::vec3(1.0f));
        }
        glUniform3fv(colorLoc, 1, glm::value_ptr(displayColor));

        glDrawArrays(GL_TRIANGLES, 0, 36);
        
    }
    glUseProgram(lightShaderProgram);

    glm::mat4 lightModel = glm::mat4(1.0f);
    lightModel = glm::translate(lightModel, lightPos);
    lightModel = glm::scale(lightModel, glm::vec3(0.2f));

    glUniformMatrix4fv(lightModelLoc, 1, GL_FALSE, glm::value_ptr(lightModel));
    glUniformMatrix4fv(lightViewLoc,  1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(lightProjLoc,  1, GL_FALSE, glm::value_ptr(projection));
    glUniform3fv(lightOnlyColorLoc, 1, glm::value_ptr(lightColor));

    glBindVertexArray(VAO);
    glDrawArrays(GL_TRIANGLES, 0, 36);

    glfwSwapBuffers(window);
    glfwPollEvents();
}
    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
    glDeleteProgram(shaderProgram);

    glfwTerminate();


    return 0;
}