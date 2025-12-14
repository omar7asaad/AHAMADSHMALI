
#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <vector>
#include <iostream>
#include <cmath>
#include <string>


#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"


const unsigned int VIEW_W = 1200;
const unsigned int VIEW_H = 800;


glm::vec3 cam_origin = glm::vec3(0.0f, 20.0f, 35.0f);
glm::vec3 cam_dir = glm::vec3(0.0f, 0.0f, -1.0f);
glm::vec3 cam_upv = glm::vec3(0.0f, 1.0f, 0.0f);

float pointer_last_x = VIEW_W / 2.0f;
float pointer_last_y = VIEW_H / 2.0f;
float yaw_angle = -90.0f;
float pitch_angle = -15.0f;
float view_fov = 45.0f;
bool pointer_first_touch = true;
float mercury_theta = 0.0f;
float venus_theta = 0.0f;

float frame_delta = 0.0f;
float frame_prev = 0.0f;


float planet_theta = 0.0f;
float satellite_theta = 0.0f;
float planet_spin = 0.0f;
float tempo_factor = 1.0f;
bool paused_flag = false;
bool awaiting_solar = false;
bool awaiting_lunar = false;


unsigned int ringEarthVAO = 0;
unsigned int ringMoonVAO = 0;
int ringEarthPoints = 0;
int ringMoonPoints = 0;


unsigned int globeVAO = 0;
int globeIndexCount = 0;


unsigned int progHandle = 0;
int uTintLoc = -1;
int uIsRingLoc = -1;



const char* VERT_SRC = R"glsl(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNrm;
layout (location = 2) in vec2 aUV;

out vec3 VPos;
out vec3 VNormal;
out vec2 VTex;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;

void main()
{
    VPos = vec3(uModel * vec4(aPos, 1.0));
    VNormal = mat3(transpose(inverse(uModel))) * aNrm;
    VTex = aUV;
    gl_Position = uProj * uView * uModel * vec4(aPos, 1.0);
}
)glsl";

const char* FRAG_SRC = R"glsl(
#version 330 core
out vec4 outColor;

in vec3 VNormal;
in vec3 VPos;
in vec2 VTex;

uniform sampler2D uTexture;
uniform vec3 uLightPos;
uniform bool uShadeOn;
uniform vec4 uTint;
uniform bool uIsRing;

void main()
{
    if (uIsRing) {
        outColor = uTint;
        return;
    }

    vec4 tex = texture(uTexture, VTex);
    if (!uShadeOn) {
        outColor = tex;
    } else {
        vec3 lightC = vec3(1.0, 0.95, 0.8);
        float ambientK = 0.1;
        vec3 ambient = ambientK * lightC;

        vec3 N = normalize(VNormal);
        vec3 L = normalize(uLightPos - VPos);
        float diff = max(dot(N, L), 0.0);
        vec3 diffuse = diff * lightC;

        vec3 result = (ambient + diffuse) * vec3(tex);
        outColor = vec4(result, 1.0);
    }
}
)glsl";


void onViewportResize(GLFWwindow* wnd, int w, int h) {
    glViewport(0, 0, w, h);
}

void cursorMoved(GLFWwindow* wnd, double xposD, double yposD) {
    float xpos = static_cast<float>(xposD);
    float ypos = static_cast<float>(yposD);

    if (pointer_first_touch) {
        pointer_last_x = xpos;
        pointer_last_y = ypos;
        pointer_first_touch = false;
    }

    float dx = xpos - pointer_last_x;
    float dy = pointer_last_y - ypos;
    pointer_last_x = xpos;
    pointer_last_y = ypos;

    const float sens = 0.1f;
    dx *= sens;
    dy *= sens;

    yaw_angle += dx;
    pitch_angle += dy;

    if (pitch_angle > 89.0f) pitch_angle = 89.0f;
    if (pitch_angle < -89.0f) pitch_angle = -89.0f;

    glm::vec3 f;
    f.x = cos(glm::radians(yaw_angle)) * cos(glm::radians(pitch_angle));
    f.y = sin(glm::radians(pitch_angle));
    f.z = sin(glm::radians(yaw_angle)) * cos(glm::radians(pitch_angle));
    cam_dir = glm::normalize(f);
}

void handleInput(GLFWwindow* wnd) {
    if (glfwGetKey(wnd, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(wnd, true);

    float camSpeed = 15.0f * frame_delta;

    // تحريك للأمام/الخلف
    if (glfwGetKey(wnd, GLFW_KEY_UP) == GLFW_PRESS)
        cam_origin += camSpeed * cam_dir;
    if (glfwGetKey(wnd, GLFW_KEY_DOWN) == GLFW_PRESS)
        cam_origin -= camSpeed * cam_dir;

    glm::vec3 right = glm::normalize(glm::cross(cam_dir, cam_upv));
    if (glfwGetKey(wnd, GLFW_KEY_LEFT) == GLFW_PRESS)
        cam_origin -= right * camSpeed;
    if (glfwGetKey(wnd, GLFW_KEY_RIGHT) == GLFW_PRESS)
        cam_origin += right * camSpeed;


    if (glfwGetKey(wnd, GLFW_KEY_G) == GLFW_PRESS) {
        awaiting_solar = true;
        awaiting_lunar = false;
        paused_flag = false;
    }
    if (glfwGetKey(wnd, GLFW_KEY_H) == GLFW_PRESS) {
        awaiting_lunar = true;
        awaiting_solar = false;
        paused_flag = false;
    }
    if (glfwGetKey(wnd, GLFW_KEY_L) == GLFW_PRESS) {
        paused_flag = false;
        awaiting_solar = false;
        awaiting_lunar = false;
        tempo_factor = 1.0f;
    }
}


unsigned int loadImageTexture(const char* filePath) {
    unsigned int id;
    glGenTextures(1, &id);

    int w, h, comps;
    stbi_set_flip_vertically_on_load(true);
    unsigned char* pixels = stbi_load(filePath, &w, &h, &comps, 0);
    if (pixels) {
        GLenum fmt = GL_RGB;
        if (comps == 1) fmt = GL_RED;
        else if (comps == 3) fmt = GL_RGB;
        else if (comps == 4) fmt = GL_RGBA;

        glBindTexture(GL_TEXTURE_2D, id);
        glTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, fmt, GL_UNSIGNED_BYTE, pixels);
        glGenerateMipmap(GL_TEXTURE_2D);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        stbi_image_free(pixels);
    }
    else {
        std::cout << "ERROR: couldn't load texture: " << filePath << std::endl;
        stbi_image_free(pixels);
    }
    return id;
}

void shaderCheck(unsigned int sh, const std::string& t) {
    int ok;
    char buf[1024];
    if (t != "PROGRAM") {
        glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            glGetShaderInfoLog(sh, 1024, NULL, buf);
            std::cout << "SHADER COMP ERROR (" << t << "):\n" << buf << std::endl;
        }
    }
    else {
        glGetProgramiv(sh, GL_LINK_STATUS, &ok);
        if (!ok) {
            glGetProgramInfoLog(sh, 1024, NULL, buf);
            std::cout << "PROGRAM LINK ERROR:\n" << buf << std::endl;
        }
    }
}

unsigned int assembleProgram(const char* vertSrc, const char* fragSrc) {
    unsigned int vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vertSrc, NULL);
    glCompileShader(vs);
    shaderCheck(vs, "VERTEX");

    unsigned int fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fragSrc, NULL);
    glCompileShader(fs);
    shaderCheck(fs, "FRAGMENT");

    unsigned int prg = glCreateProgram();
    glAttachShader(prg, vs);
    glAttachShader(prg, fs);
    glLinkProgram(prg);
    shaderCheck(prg, "PROGRAM");

    glDeleteShader(vs);
    glDeleteShader(fs);

    return prg;
}


void assembleGlobe()
{
    if (globeVAO != 0) return;

    std::vector<glm::vec3> pts;
    std::vector<glm::vec3> nrms;
    std::vector<glm::vec2> uvs;
    std::vector<unsigned int> idx;

    const unsigned int SEG_X = 64;
    const unsigned int SEG_Y = 64;
    const float PI = 3.14159265359f;

    for (unsigned int x = 0; x <= SEG_X; ++x) {
        for (unsigned int y = 0; y <= SEG_Y; ++y) {
            float xs = (float)x / (float)SEG_X;
            float ys = (float)y / (float)SEG_Y;
            float xP = std::cos(xs * 2.0f * PI) * std::sin(ys * PI);
            float yP = std::cos(ys * PI);
            float zP = std::sin(xs * 2.0f * PI) * std::sin(ys * PI);

            pts.push_back(glm::vec3(xP, yP, zP));
            nrms.push_back(glm::vec3(xP, yP, zP));
            uvs.push_back(glm::vec2(xs, ys));
        }
    }

    bool odd = false;
    for (unsigned int y = 0; y < SEG_Y; ++y) {
        if (!odd) {
            for (unsigned int x = 0; x <= SEG_X; ++x) {
                idx.push_back(y * (SEG_X + 1) + x);
                idx.push_back((y + 1) * (SEG_X + 1) + x);
            }
        }
        else {
            for (int x = SEG_X; x >= 0; --x) {
                idx.push_back((y + 1) * (SEG_X + 1) + x);
                idx.push_back(y * (SEG_X + 1) + x);
            }
        }
        odd = !odd;
    }

    globeIndexCount = static_cast<int>(idx.size());

    std::vector<float> interleaved;
    interleaved.reserve(pts.size() * 8);
    for (size_t i = 0; i < pts.size(); ++i) {
        interleaved.push_back(pts[i].x);
        interleaved.push_back(pts[i].y);
        interleaved.push_back(pts[i].z);

        interleaved.push_back(nrms[i].x);
        interleaved.push_back(nrms[i].y);
        interleaved.push_back(nrms[i].z);

        interleaved.push_back(uvs[i].x);
        interleaved.push_back(uvs[i].y);
    }

    unsigned int vbo, ebo;
    glGenVertexArrays(1, &globeVAO);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);

    glBindVertexArray(globeVAO);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)interleaved.size() * sizeof(float), interleaved.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)idx.size() * sizeof(unsigned int), idx.data(), GL_STATIC_DRAW);

    GLsizei stride = (3 + 3 + 2) * sizeof(float);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);

    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));

    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));

    glBindVertexArray(0);
}

void drawGlobe()
{
    if (globeVAO == 0) assembleGlobe();
    glBindVertexArray(globeVAO);
    glDrawElements(GL_TRIANGLE_STRIP, globeIndexCount, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
}

unsigned int makeRingVAO(float major, float minor, int segs, int& outPoints)
{
    std::vector<float> v;
    v.reserve((segs + 1) * 3);
    for (int i = 0; i <= segs; ++i) {
        float deg = ((float)i / (float)segs) * 360.0f;
        float r = glm::radians(deg);
        v.push_back(major * cos(r));
        v.push_back(0.0f);
        v.push_back(minor * sin(r));
    }
    outPoints = segs + 1;

    unsigned int VAO, VBO;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glBindVertexArray(0);
    return VAO;
}

void evaluateSyzygy()
{
    float e = fmod(planet_theta, 360.0f);
    float m = fmod(satellite_theta, 360.0f);
    if (e < 0) e += 360.0f;
    if (m < 0) m += 360.0f;

    float tol = 2.0f;

    if (awaiting_solar) {
        float d = fabs(e - m);
        if (d < tol || d > 360.0f - tol) {
            paused_flag = true;
            awaiting_solar = false;
            tempo_factor = 1.0f;
        }
        else {
            tempo_factor = 5.0f;
        }
    }

    if (awaiting_lunar) {
        float ang_sep = fabs(fmod(m - e + 360.0f, 360.0f));
        if (fabs(ang_sep - 180.0f) < tol) {
            paused_flag = true;
            awaiting_lunar = false;
            tempo_factor = 1.0f;
        }
        else {
            tempo_factor = 5.0f;
        }
    }
}
unsigned int starsVAO = 0;
unsigned int starsVBO = 0;
int starsCount = 0;
void createStars(int count = 1500, float radius = 80.0f)
{
    std::vector<glm::vec3> stars;
    stars.reserve(count);

    for (int i = 0; i < count; i++) {
        float x = ((rand() % 2000) / 1000.0f - 1.0f) * radius;
        float y = ((rand() % 2000) / 1000.0f - 1.0f) * radius;
        float z = ((rand() % 2000) / 1000.0f - 1.0f) * radius;
        stars.emplace_back(x, y, z);
    }

    starsCount = count;

    glGenVertexArrays(1, &starsVAO);
    glGenBuffers(1, &starsVBO);

    glBindVertexArray(starsVAO);
    glBindBuffer(GL_ARRAY_BUFFER, starsVBO);
    glBufferData(GL_ARRAY_BUFFER,
        stars.size() * sizeof(glm::vec3),
        stars.data(),
        GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), (void*)0);
    glEnableVertexAttribArray(0);

    glBindVertexArray(0);
}

int main()
{
    if (!glfwInit()) {
        std::cout << "INIT GLFW FAILED\n";
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* win = glfwCreateWindow(VIEW_W, VIEW_H, "Cosmos Rework - Studio", NULL, NULL);
    if (!win) {
        std::cout << "WINDOW CREATE FAILED\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(win);
    glfwSetFramebufferSizeCallback(win, onViewportResize);
    glfwSetCursorPosCallback(win, nullptr);
    glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_NORMAL);


    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "GLAD INIT FAILED\n";
        return -1;
    }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);


    progHandle = assembleProgram(VERT_SRC, FRAG_SRC);
    createStars();

    glUseProgram(progHandle);


    uTintLoc = glGetUniformLocation(progHandle, "uTint");
    uIsRingLoc = glGetUniformLocation(progHandle, "uIsRing");
    int texULoc = glGetUniformLocation(progHandle, "uTexture");
    glUniform1i(texULoc, 0);


    assembleGlobe();

    const int SEGMENTS = 100;
    ringEarthVAO = makeRingVAO(12.0f, 9.0f, SEGMENTS, ringEarthPoints);
    ringMoonVAO = makeRingVAO(2.5f, 2.5f, SEGMENTS, ringMoonPoints);


    unsigned int texSun = loadImageTexture("./textures/sun.jpg");
    unsigned int texEarth = loadImageTexture("./textures/earth.jpg");
    unsigned int texMoon = loadImageTexture("./textures/moon.jpg");
    while (!glfwWindowShouldClose(win)) {
        float cur = static_cast<float>(glfwGetTime());
        frame_delta = cur - frame_prev;
        frame_prev = cur;

        handleInput(win);

        if (!paused_flag) {
            planet_theta += 20.0f * frame_delta * tempo_factor;
            satellite_theta += 40.0f * frame_delta * tempo_factor;
            planet_spin += 50.0f * frame_delta * tempo_factor;


            mercury_theta += 32.0f * frame_delta * tempo_factor;
            venus_theta += 15.0f * frame_delta * tempo_factor;

            evaluateSyzygy();
        }


        glClearColor(0.05f, 0.05f, 0.05f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(progHandle);
        glUniform1i(uIsRingLoc, GL_TRUE);
        glUniform1i(glGetUniformLocation(progHandle, "uShadeOn"), GL_FALSE);
        glUniform4f(uTintLoc, 1.0f, 1.0f, 1.0f, 1.0f);

        glm::mat4 starModel = glm::mat4(1.0f);
        glUniformMatrix4fv(glGetUniformLocation(progHandle, "uModel"),
            1, GL_FALSE, glm::value_ptr(starModel));

        glPointSize(2.0f);
        glBindVertexArray(starsVAO);
        glDrawArrays(GL_POINTS, 0, starsCount);
        glBindVertexArray(0);

        glUniform1i(uIsRingLoc, GL_FALSE);

        glUseProgram(progHandle);


        glm::mat4 proj = glm::perspective(glm::radians(view_fov), (float)VIEW_W / (float)VIEW_H, 0.1f, 100.0f);
        glm::mat4 view = glm::lookAt(cam_origin, cam_origin + cam_dir, cam_upv);

        glUniformMatrix4fv(glGetUniformLocation(progHandle, "uView"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(progHandle, "uProj"), 1, GL_FALSE, glm::value_ptr(proj));
        glUniform3f(glGetUniformLocation(progHandle, "uLightPos"), 0.0f, 0.0f, 0.0f);


        float major = 12.0f, minor = 9.0f;
        float px = major * cos(glm::radians(planet_theta));
        float pz = minor * sin(glm::radians(planet_theta));
        glm::vec3 planetPos = glm::vec3(px, 0.0f, pz);


        glUniform1i(uIsRingLoc, GL_TRUE);
        glUniform1i(glGetUniformLocation(progHandle, "uShadeOn"), GL_FALSE);
        glLineWidth(2.0f);

        glm::mat4 ringM = glm::mat4(1.0f);
        glUniformMatrix4fv(glGetUniformLocation(progHandle, "uModel"), 1, GL_FALSE, glm::value_ptr(ringM));


        glUniform4f(uTintLoc, 1.0f, 0.0f, 0.0f, 1.0f);
        glBindVertexArray(ringEarthVAO);
        glDrawArrays(GL_LINE_LOOP, 0, ringEarthPoints);


        glUniform4f(uTintLoc, 0.5f, 0.5f, 0.5f, 1.0f);
        glBindVertexArray(ringMoonVAO);
        glm::mat4 moonRingModel = glm::translate(glm::mat4(1.0f), planetPos);
        glUniformMatrix4fv(glGetUniformLocation(progHandle, "uModel"), 1, GL_FALSE, glm::value_ptr(moonRingModel));
        glDrawArrays(GL_LINE_LOOP, 0, ringMoonPoints);

        glUniformMatrix4fv(glGetUniformLocation(progHandle, "uModel"), 1, GL_FALSE, glm::value_ptr(glm::mat4(1.0f)));
        glUniform1i(uIsRingLoc, GL_FALSE);

        \
            glm::mat4 model = glm::mat4(1.0f);
        model = glm::scale(model, glm::vec3(3.0f));
        glUniformMatrix4fv(glGetUniformLocation(progHandle, "uModel"), 1, GL_FALSE, glm::value_ptr(model));
        glUniform1i(glGetUniformLocation(progHandle, "uShadeOn"), GL_FALSE);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texSun);
        drawGlobe();


        float mercuryDist = 6.0f;
        glm::vec3 mercuryPos(mercuryDist * cos(glm::radians(mercury_theta)), 0.0f, mercuryDist * sin(glm::radians(mercury_theta)));
        model = glm::mat4(1.0f);
        model = glm::translate(model, mercuryPos);
        model = glm::scale(model, glm::vec3(0.35f));
        glUniformMatrix4fv(glGetUniformLocation(progHandle, "uModel"), 1, GL_FALSE, glm::value_ptr(model));
        glUniform1i(glGetUniformLocation(progHandle, "uShadeOn"), GL_TRUE);
        glUniform4f(uTintLoc, 0.5f, 0.5f, 0.5f, 1.0f);
        drawGlobe();


        float venusDist = 9.0f;
        glm::vec3 venusPos(venusDist * cos(glm::radians(venus_theta)), 0.0f, venusDist * sin(glm::radians(venus_theta)));
        model = glm::mat4(1.0f);
        model = glm::translate(model, venusPos);
        model = glm::scale(model, glm::vec3(0.7f));
        glUniformMatrix4fv(glGetUniformLocation(progHandle, "uModel"), 1, GL_FALSE, glm::value_ptr(model));
        glUniform1i(glGetUniformLocation(progHandle, "uShadeOn"), GL_TRUE);
        glUniform4f(uTintLoc, 1.0f, 0.5f, 0.0f, 1.0f);
        drawGlobe();


        model = glm::mat4(1.0f);
        model = glm::translate(model, planetPos);
        model = glm::rotate(model, glm::radians(planet_spin), glm::vec3(0.0f, 1.0f, 0.0f));
        glUniformMatrix4fv(glGetUniformLocation(progHandle, "uModel"), 1, GL_FALSE, glm::value_ptr(model));
        glUniform1i(glGetUniformLocation(progHandle, "uShadeOn"), GL_TRUE);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texEarth);
        drawGlobe();


        model = glm::mat4(1.0f);
        model = glm::translate(model, planetPos);
        float satDist = 2.5f;
        model = glm::translate(model, glm::vec3(satDist * cos(glm::radians(satellite_theta)), 0.0f, satDist * sin(glm::radians(satellite_theta))));
        model = glm::scale(model, glm::vec3(0.4f));
        glUniformMatrix4fv(glGetUniformLocation(progHandle, "uModel"), 1, GL_FALSE, glm::value_ptr(model));
        glUniform1i(glGetUniformLocation(progHandle, "uShadeOn"), GL_TRUE);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texMoon);
        drawGlobe();

        glfwSwapBuffers(win);
        glfwPollEvents();
    }


    glfwTerminate();
    return 0;
}
