#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <cmath>
#include <iostream>
#include <vector>
#include <algorithm>
#include <filesystem>
#include <array>
#include <cctype>

// Define PI constant (M_PI isn't guaranteed on all platforms)
static constexpr double PI = 3.14159265358979323846;

// Include stb_image declarations (implementation provided separately in external/)
#include "stb_image.h"

static void drawSphere(float radius, int lats, int longs) {
    for (int i = 0; i <= lats; ++i) {
        float lat0 = (float)(PI * (-0.5 + (double)(i - 1) / lats));
        float z0 = sinf(lat0) * radius;
        float zr0 = cosf(lat0) * radius;

        float lat1 = (float)(PI * (-0.5 + (double)i / lats));
        float z1 = sinf(lat1) * radius;
        float zr1 = cosf(lat1) * radius;

        glBegin(GL_QUAD_STRIP);
        for (int j = 0; j <= longs; ++j) {
            float lng = (float)(2.0 * PI * (double)(j - 1) / longs);
            float x = cosf(lng);
            float y = sinf(lng);

            glNormal3f(x * (zr0 / radius), y * (zr0 / radius), z0 / radius);
            glVertex3f(x * zr0, y * zr0, z0);

            glNormal3f(x * (zr1 / radius), y * (zr1 / radius), z1 / radius);
            glVertex3f(x * zr1, y * zr1, z1);
        }
        glEnd();
    }
}

// Camera control state for orbiting the scene with mouse
static float camYaw = 0.0f;   // degrees
static float camPitch = 10.0f; // degrees
static float camDist = 6.0f;
static bool mouseDown = false;
static double lastMouseX = 0.0, lastMouseY = 0.0;

static void cursor_pos_callback(GLFWwindow* window, double xpos, double ypos) {
    if (mouseDown) {
        float dx = (float)(xpos - lastMouseX);
        float dy = (float)(ypos - lastMouseY);
        camYaw += dx * 0.25f;
        camPitch += dy * 0.25f;
        camPitch = std::clamp(camPitch, -89.0f, 89.0f);
    }
    lastMouseX = xpos; lastMouseY = ypos;
}

static void mouse_button_callback(GLFWwindow* window, int button, int action, int mods) {
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        if (action == GLFW_PRESS) {
            mouseDown = true;
            glfwGetCursorPos(window, &lastMouseX, &lastMouseY);
        } else {
            mouseDown = false;
        }
    }
}

static void scroll_callback(GLFWwindow* window, double xoff, double yoff) {
    // zoom
    camDist *= (float)pow(0.9, yoff);
    camDist = std::clamp(camDist, 1.5f, 30.0f);
}

int main() {
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW\n";
        return -1;
    }

    // Request a compatibility profile/context so immediate-mode calls work
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

    GLFWwindow* window = glfwCreateWindow(800, 600, "Rotating White Sphere", nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW window\n";
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    // Initialize GLEW (requires a valid context)
    GLenum glewErr = glewInit();
    if (glewErr != GLEW_OK) {
        std::cerr << "Failed to initialize GLEW: " << (const char*)glewGetErrorString(glewErr) << "\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    glEnable(GL_DEPTH_TEST);

    // Build a simple shader program
    const char* vertSrc = R"GLSL(#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec2 aTexCoord;
layout(location=3) in vec3 aTangent;
uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;
out vec3 Normal;
out vec3 FragPos;
out vec2 UV;
out vec3 T;
out vec3 B;
void main() {
    FragPos = vec3(uModel * vec4(aPos,1.0));
    // transform normal and tangent to world space (assuming model has no non-uniform scale)
    mat3 normalMat = mat3(transpose(inverse(uModel)));
    vec3 N = normalize(normalMat * aNormal);
    vec3 Tan = normalize(mat3(uModel) * aTangent);
    vec3 Bit = normalize(cross(N, Tan));
    Normal = N;
    T = Tan;
    B = Bit;
    UV = aTexCoord;
    gl_Position = uProj * uView * vec4(FragPos, 1.0);
}
)GLSL";

    const char* fragSrc = R"GLSL(#version 330 core
in vec3 Normal;
in vec3 FragPos;
in vec2 UV;
in vec3 T;
in vec3 B;
out vec4 FragColor;
uniform vec3 lightPos;
uniform vec3 viewPos;
uniform vec3 color;
uniform bool uUseTerrainTex;
uniform sampler2D uTerrainAlbedo;
uniform sampler2D uTerrainNormal;
uniform sampler2D uSkyTex;
uniform vec4 uTerrainBounds; // xMin, xMax, zMin, zMax
uniform vec3 uFogColor;
uniform float uFogDensity;
uniform bool uIsSky;
void main() {
    if (uIsSky) {
        FragColor = texture(uSkyTex, UV) * 0.7; // Toned down sky
        return;
    }
    vec3 N = normalize(Normal);
    vec3 L = normalize(lightPos - FragPos);
    vec3 V = normalize(viewPos - FragPos);
    vec3 baseColor = color;
    if (uUseTerrainTex) {
        float xMin = uTerrainBounds.x; float xMax = uTerrainBounds.y;
        float zMin = uTerrainBounds.z; float zMax = uTerrainBounds.w;
        vec2 planarUV = vec2((FragPos.x - xMin) / (xMax - xMin), (FragPos.z - zMin) / (zMax - zMin));
        vec2 uv = clamp(planarUV, 0.0, 1.0);
        baseColor = texture(uTerrainAlbedo, uv).rgb;
        vec3 nSample = texture(uTerrainNormal, uv).rgb;
        nSample = normalize(nSample * 2.0 - 1.0);
        mat3 TBN = mat3(normalize(T), normalize(B), N);
        N = normalize(TBN * nSample);
    }
    float diff = max(dot(N,L), 0.0);
    vec3 R = reflect(-L,N);
    float spec = pow(max(dot(R,V), 0.0), 32.0);
    vec3 ambient = 0.05 * baseColor; // Super low ambient
    vec3 diffuse = diff * baseColor * 0.4; // Toned down further
    vec3 specular = spec * vec3(0.5); // Toned down specular
    vec3 result = (ambient + diffuse + specular);
    float dist = length(FragPos - viewPos);
    float fogFactor = 1.0 - exp(-uFogDensity * dist * dist);
    vec3 finalCol = mix(result, uFogColor, clamp(fogFactor, 0.0, 1.0));
    FragColor = vec4(finalCol, 1.0);
}
)GLSL";

    auto compile = [](GLenum type, const char* src)->GLuint {
        GLuint s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char buf[1024]; glGetShaderInfoLog(s, 1024, nullptr, buf);
            std::cerr << "Shader compile error: " << buf << "\n";
        }
        return s;
    };

    GLuint vs = compile(GL_VERTEX_SHADER, vertSrc);
    GLuint fs = compile(GL_FRAGMENT_SHADER, fragSrc);
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs); glAttachShader(prog, fs);
    glLinkProgram(prog);
    GLint ok; glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) { char buf[1024]; glGetProgramInfoLog(prog,1024,nullptr,buf); std::cerr<<"Link error: "<<buf<<"\n"; }
    glDeleteShader(vs); glDeleteShader(fs);

    // set up mouse callbacks
    glfwSetCursorPosCallback(window, cursor_pos_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetScrollCallback(window, scroll_callback);

    // Generate sphere mesh (positions, normals, UVs, tangents)
    std::vector<float> verts; // x,y,z, nx,ny,nz, u,v, tx,ty,tz (11 floats)
    std::vector<unsigned int> idx;
    const int lat = 64, lon = 64;
    for (int i=0;i<=lat;i++){
        float v = (float)i/lat;
        float phi = (v - 0.5f) * (float)PI; 
        for (int j=0;j<=lon;j++){
            float u = (float)j/lon;
            float theta = u * 2.0f * (float)PI;
            float x = cosf(phi)*cosf(theta);
            float y = sinf(phi);
            float z = cosf(phi)*sinf(theta);
            // pos
            verts.push_back(x); verts.push_back(y); verts.push_back(z);
            // normal
            verts.push_back(x); verts.push_back(y); verts.push_back(z);
            // uv
            verts.push_back(u); verts.push_back(v);
            // tangent (perpendicular to normal and up)
            float tx = -sinf(theta);
            float ty = 0.0f;
            float tz = cosf(theta);
            verts.push_back(tx); verts.push_back(ty); verts.push_back(tz);
        }
    }
    for (int i=0;i<lat;i++){
        for (int j=0;j<lon;j++){
            int a = i*(lon+1) + j;
            int b = a + lon + 1;
            idx.push_back(a);
            idx.push_back(b);
            idx.push_back(a+1);
            idx.push_back(a+1);
            idx.push_back(b);
            idx.push_back(b+1);
        }
    }

    GLuint VAO, VBO, EBO;
    glGenVertexArrays(1,&VAO);
    glGenBuffers(1,&VBO);
    glGenBuffers(1,&EBO);
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, verts.size()*sizeof(float), verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size()*sizeof(unsigned int), idx.data(), GL_STATIC_DRAW);
    
    const int sphereStride = 11;
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sphereStride*sizeof(float),(void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sphereStride*sizeof(float),(void*)(3*sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sphereStride*sizeof(float),(void*)(6*sizeof(float)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3,3,GL_FLOAT,GL_FALSE,sphereStride*sizeof(float),(void*)(8*sizeof(float)));
    glBindVertexArray(0);


    // Uniform locations
    GLint locModel = glGetUniformLocation(prog, "uModel");
    GLint locView = glGetUniformLocation(prog, "uView");
    GLint locProj = glGetUniformLocation(prog, "uProj");
    GLint locLight = glGetUniformLocation(prog, "lightPos");
    GLint locViewPos = glGetUniformLocation(prog, "viewPos");
    GLint locColor = glGetUniformLocation(prog, "color");
    GLint locUseTex = glGetUniformLocation(prog, "uUseTerrainTex");
    GLint locAlbedo = glGetUniformLocation(prog, "uTerrainAlbedo");
    GLint locNormal = glGetUniformLocation(prog, "uTerrainNormal");
    GLint locBounds = glGetUniformLocation(prog, "uTerrainBounds");
    GLint locIsSky = glGetUniformLocation(prog, "uIsSky");
    GLint locSkyTex = glGetUniformLocation(prog, "uSkyTex");

    auto perspective = [](float fovy_deg, float aspect, float zn, float zf, float* out){
        float f = 1.0f / tanf(fovy_deg * (float)PI / 360.0f);
        // column-major
        out[0]=f/aspect; out[1]=0; out[2]=0; out[3]=0;
        out[4]=0; out[5]=f; out[6]=0; out[7]=0;
        out[8]=0; out[9]=0; out[10]=(zf+zn)/(zn-zf); out[11]=-1;
        out[12]=0; out[13]=0; out[14]=(2*zf*zn)/(zn-zf); out[15]=0;
    };

    auto lookAt = [](float eyeX,float eyeY,float eyeZ,float cx,float cy,float cz,float upX,float upY,float upZ,float* out){
        float fx = cx-eyeX, fy=cy-eyeY, fz=cz-eyeZ;
        float rlf = 1.0f / sqrtf(fx*fx+fy*fy+fz*fz);
        fx*=rlf; fy*=rlf; fz*=rlf;
        float sx = fy*upZ - fz*upY;
        float sy = fz*upX - fx*upZ;
        float sz = fx*upY - fy*upX;
        float rls = 1.0f / sqrtf(sx*sx+sy*sy+sz*sz);
        sx*=rls; sy*=rls; sz*=rls;
        float ux = sy*fz - sz*fy;
        float uy = sz*fx - sx*fz;
        float uz = sx*fy - sy*fx;
        out[0]=sx; out[1]=ux; out[2]= -fx; out[3]=0;
        out[4]=sy; out[5]=uy; out[6]= -fy; out[7]=0;
        out[8]=sz; out[9]=uz; out[10]= -fz; out[11]=0;
        out[12]= -(sx*eyeX + sy*eyeY + sz*eyeZ);
        out[13]= -(ux*eyeX + uy*eyeY + uz*eyeZ);
        out[14]= fx*eyeX + fy*eyeY + fz*eyeZ;
        out[15]=1;
    };

    // Projectile motion parameters
    const float g = -9.81f; // gravity (m/s^2)
    // Cliff parameters
    const float cliffTopX = -1.0f;
    const float cliffTopY = 1.2f; // height of cliff top
    const float cliffZ = 0.0f;
    // Ball initial conditions (placed on cliff edge)
    const float ballRadius = 0.5f; // Bigger ball!
    const float ballX0 = cliffTopX;
    const float ballY0 = cliffTopY + ballRadius; // Ball sits on top of the cliff
    const float ballZ0 = 0.0f;
    const float initialSpeed = 3.0f; // horizontal speed m/s
    const float vx0 = initialSpeed; // to the +X direction
    const float vy0 = 0.0f; // initial vertical velocity

    const float groundY = -1.5f; // ground plane y

    // Generate a large flat ground plane (4 vertices)
    float groundLevel = groundY - 0.05f; // Drop slightly to prevent Z-fighting
    float groundVerts[] = {
        -100.0f, groundLevel, -100.0f,  0,1,0,  0,0,  0,0,0,
         100.0f, groundLevel, -100.0f,  0,1,0,  1,0,  0,0,0,
         100.0f, groundLevel,  100.0f,  0,1,0,  1,1,  0,0,0,
        -100.0f, groundLevel,  100.0f,  0,1,0,  0,1,  0,0,0
    };
    unsigned int groundIdx_arr[] = { 0,1,2, 0,2,3 }; // avoid name collision with idx
    GLuint groundVAO, groundVBO, groundEBO;
    glGenVertexArrays(1, &groundVAO);
    glGenBuffers(1, &groundVBO);
    glGenBuffers(1, &groundEBO);
    glBindVertexArray(groundVAO);
    glBindBuffer(GL_ARRAY_BUFFER, groundVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(groundVerts), groundVerts, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, groundEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(groundIdx_arr), groundIdx_arr, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,11*sizeof(float),(void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,11*sizeof(float),(void*)(3*sizeof(float)));
    glEnableVertexAttribArray(2); glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,11*sizeof(float),(void*)(6*sizeof(float)));
    glBindVertexArray(0);

    float launchTime = (float)glfwGetTime();
    bool launched = true;
    bool simPaused = false;

    float simSpeed = 3.0f; // mutable initial horizontal speed (m/s)
    float simVyInit = 0.0f; // mutable initial vertical speed
    float lastTime = (float)glfwGetTime();
    float spinAngle = 0.0f;

    // Start with these initial conditions
    float cur_vx0 = simSpeed;
    float cur_vy0 = simVyInit;
    float cur_launchX = ballX0;
    float cur_launchY = ballY0;

    // Key edge detection
    bool prevR = false, prevSpace = false, prevUp = false, prevDown = false;

    // Generate a heightfield terrain to simulate a cliff and ground
    std::vector<float> terrainVerts;
    std::vector<unsigned int> terrainIdx;
    const int gx = 128; // resolution X
    const int gz = 64;  // resolution Z
    const float xMin = -4.0f, xMax = 4.0f;
    const float zMin = -6.0f, zMax = 6.0f;
    const float cliffWidth = 2.0f;
    // vertex layout: pos(3), normal(3), uv(2), tangent(3) => 11 floats
    terrainVerts.reserve((gx+1)*(gz+1)*11);

    auto heightAt = [&](float x, float z)->float {
        // plateau on the left of cliffTopX, slope to ground on the right
        float h;
        if (x <= cliffTopX) h = cliffTopY;
        else {
            float t = (x - cliffTopX) / cliffWidth;
            t = std::clamp(t, 0.0f, 1.0f);
            // smoothstep
            t = t * t * (3 - 2 * t);
            h = cliffTopY * (1.0f - t) + groundY * t;
        }
        // small variation to look more natural
        float noise = 0.05f * sinf((x+z)*1.5f) * cosf((x-z)*0.7f);
        return h + noise;
    };

    // generate grid
    for (int iz = 0; iz <= gz; ++iz) {
        float z = zMin + (zMax - zMin) * (float)iz / gz;
        for (int ix = 0; ix <= gx; ++ix) {
            float x = xMin + (xMax - xMin) * (float)ix / gx;
            float y = heightAt(x, z);
            // approximate normal via central differences
            float hx1 = heightAt(x + 0.01f, z);
            float hx0 = heightAt(x - 0.01f, z);
            float hz1 = heightAt(x, z + 0.01f);
            float hz0 = heightAt(x, z - 0.01f);
            float nx = hx0 - hx1;
            float ny = 2.0f * 0.01f;
            float nz = hz0 - hz1;
            float len = sqrtf(nx*nx + ny*ny + nz*nz);
            if (len == 0) len = 1.0f;
            nx /= len; ny /= len; nz /= len;
            // compute planar uv in grid space
            float u = (float)ix / (float)gx;
            float v = (float)iz / (float)gz;
            terrainVerts.push_back(x); terrainVerts.push_back(y); terrainVerts.push_back(z);
            terrainVerts.push_back(nx); terrainVerts.push_back(ny); terrainVerts.push_back(nz);
            terrainVerts.push_back(u); terrainVerts.push_back(v);
            // placeholder tangent (will compute per-triangle and accumulate)
            terrainVerts.push_back(0.0f); terrainVerts.push_back(0.0f); terrainVerts.push_back(0.0f);
        }
    }

    for (int iz = 0; iz < gz; ++iz) {
        for (int ix = 0; ix < gx; ++ix) {
            int a = iz * (gx + 1) + ix;
            int b = a + (gx + 1);
            terrainIdx.push_back(a);
            terrainIdx.push_back(b);
            terrainIdx.push_back(a+1);
            terrainIdx.push_back(a+1);
            terrainIdx.push_back(b);
            terrainIdx.push_back(b+1);
        }
    }

    // compute per-vertex tangents (accumulate then orthonormalize)
    const int stride = 11;
    int vertCount = (int)terrainVerts.size() / stride;
    std::vector<float> tanAccum(vertCount * 3);
    for (size_t i = 0; i + 2 < terrainIdx.size(); i += 3) {
        int ia = terrainIdx[i+0];
        int ib = terrainIdx[i+1];
        int ic = terrainIdx[i+2];
        auto getPos = [&](int idx)->std::array<float,3> {
            int off = idx * stride;
            return { terrainVerts[off+0], terrainVerts[off+1], terrainVerts[off+2] };
        };
        auto getUV = [&](int idx)->std::array<float,2> {
            int off = idx * stride;
            return { terrainVerts[off+6], terrainVerts[off+7] };
        };
        auto p0 = getPos(ia); auto p1 = getPos(ib); auto p2 = getPos(ic);
        auto uv0 = getUV(ia); auto uv1 = getUV(ib); auto uv2 = getUV(ic);
        float x1 = p1[0] - p0[0]; float y1 = p1[1] - p0[1]; float z1 = p1[2] - p0[2];
        float x2 = p2[0] - p0[0]; float y2 = p2[1] - p0[1]; float z2 = p2[2] - p0[2];
        float s1 = uv1[0] - uv0[0]; float t1 = uv1[1] - uv0[1];
        float s2 = uv2[0] - uv0[0]; float t2 = uv2[1] - uv0[1];
        float denom = (s1 * t2 - s2 * t1);
        float r = denom == 0.0f ? 0.0f : 1.0f / denom;
        float tx = (t2 * x1 - t1 * x2) * r;
        float ty = (t2 * y1 - t1 * y2) * r;
        float tz = (t2 * z1 - t1 * z2) * r;
        // accumulate
        tanAccum[ia*3 + 0] += tx; tanAccum[ia*3 + 1] += ty; tanAccum[ia*3 + 2] += tz;
        tanAccum[ib*3 + 0] += tx; tanAccum[ib*3 + 1] += ty; tanAccum[ib*3 + 2] += tz;
        tanAccum[ic*3 + 0] += tx; tanAccum[ic*3 + 1] += ty; tanAccum[ic*3 + 2] += tz;
    }
    // write back orthonormalized tangents
    for (int vi = 0; vi < vertCount; ++vi) {
        int off = vi * stride;
        // normal
        float nx = terrainVerts[off+3]; float ny = terrainVerts[off+4]; float nz = terrainVerts[off+5];
        float tx = tanAccum[vi*3 + 0]; float ty = tanAccum[vi*3 + 1]; float tz = tanAccum[vi*3 + 2];
        // Gram-Schmidt orthogonalize
        float dotNT = nx*tx + ny*ty + nz*tz;
        tx -= nx * dotNT; ty -= ny * dotNT; tz -= nz * dotNT;
        float len = sqrtf(tx*tx + ty*ty + tz*tz);
        if (len < 1e-6f) { tx = 1.0f; ty = 0.0f; tz = 0.0f; }
        else { tx /= len; ty /= len; tz /= len; }
        terrainVerts[off+8] = tx; terrainVerts[off+9] = ty; terrainVerts[off+10] = tz;
    }

    GLuint terrainVAO, terrainVBO, terrainEBO;
    glGenVertexArrays(1, &terrainVAO);
    glGenBuffers(1, &terrainVBO);
    glGenBuffers(1, &terrainEBO);
    glBindVertexArray(terrainVAO);
    glBindBuffer(GL_ARRAY_BUFFER, terrainVBO);
    glBufferData(GL_ARRAY_BUFFER, terrainVerts.size()*sizeof(float), terrainVerts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, terrainEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, terrainIdx.size()*sizeof(unsigned int), terrainIdx.data(), GL_STATIC_DRAW);
    // pos
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,stride*sizeof(float),(void*)0);
    // normal
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,stride*sizeof(float),(void*)(3*sizeof(float)));
    // uv
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,stride*sizeof(float),(void*)(6*sizeof(float)));
    // tangent
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3,3,GL_FLOAT,GL_FALSE,stride*sizeof(float),(void*)(8*sizeof(float)));
    glBindVertexArray(0);

    float lastFrame = (float)glfwGetTime();


    // try to load textures from assets/terrain/ and assets/sky/
    stbi_set_flip_vertically_on_load(1);
    
    std::string terrainAlbedoPath = "assets/terrain/Grass005_2K-JPG_Color.jpg";
    std::string terrainNormalPath = "assets/terrain/Grass005_2K-JPG_NormalGL.jpg";
    std::string skyPath           = "assets/sky/sky.jpg";

    auto loadTexture = [&](const std::string &path)->GLuint{
        int w, h, channels;
        unsigned char *data = stbi_load(path.c_str(), &w, &h, &channels, 0);
        if (!data) {
            std::cerr << "Failed to load texture: " << path << " (" << stbi_failure_reason() << ")\n";
            return 0u;
        }
        GLenum format = (channels==4?GL_RGBA:GL_RGB);
        GLuint tex; glGenTextures(1, &tex); 
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D,0,format,w,h,0,format,GL_UNSIGNED_BYTE,data);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        stbi_image_free(data);
        return tex;
    };

    GLuint terrainAlbedoTex = 0, terrainNormalTex = 0, skyTexture = 0;
    if (!terrainAlbedoPath.empty()) terrainAlbedoTex = loadTexture(terrainAlbedoPath);
    if (!terrainNormalPath.empty()) terrainNormalTex = loadTexture(terrainNormalPath);
    if (!skyPath.empty()) skyTexture = loadTexture(skyPath);

    // try to load a sky image and compute its average color for fog/clear color
    float skyAvgR = 0.5f, skyAvgG = 0.7f, skyAvgB = 0.9f;
    bool haveSky = false;
    
    if (skyTexture != 0) {
        haveSky = true;
        // (existing average color logic replaced by sky rendering, but keep variables for fog)
    }
    while (!glfwWindowShouldClose(window)) {
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        if (height==0) height=1;
        glViewport(0,0,width,height);

        float now = (float)glfwGetTime();
        float dt = now - lastFrame; lastFrame = now;

        // --- Keyboard: Reset (R), Pause/Resume (Space), Adjust speed (Up/Down) ---
        bool currR     = (glfwGetKey(window, GLFW_KEY_R)     == GLFW_PRESS);
        bool currSpace = (glfwGetKey(window, GLFW_KEY_SPACE)  == GLFW_PRESS);
        bool currUp    = (glfwGetKey(window, GLFW_KEY_UP)     == GLFW_PRESS);
        bool currDown  = (glfwGetKey(window, GLFW_KEY_DOWN)   == GLFW_PRESS);

        if (currUp && !prevUp)    { simSpeed = std::min(simSpeed + 1.0f, 30.0f); }
        if (currDown && !prevDown){ simSpeed = std::max(simSpeed - 1.0f, 0.0f); }

        if (currSpace && !prevSpace) { simPaused = !simPaused; }

        if (currR && !prevR) {
            launchTime  = now;
            spinAngle   = 0.0f;
            simPaused   = false;
            cur_vx0     = simSpeed;
            cur_vy0     = simVyInit;
        }
        prevR = currR; prevSpace = currSpace;
        prevUp = currUp; prevDown = currDown;

        // compute time since launch (pause freezes time)
        float t = (!simPaused && launched ? now - launchTime : 0.0f);
        if (simPaused) launchTime = now - t; // freeze clock

        // analytical projectile motion
        float ballX = ballX0 + cur_vx0 * t;
        float ballY = ballY0 + cur_vy0 * t + 0.5f * g * t * t;
        float ballZ = ballZ0;

        bool onGround = false;
        if (ballY - ballRadius <= groundY) {
            ballY = groundY + ballRadius;
            onGround = true;
        }

        // update spin for visual
        if (!onGround) spinAngle += 180.0f * dt;

        float proj[16]; perspective(45.0f, (float)width/height, 0.1f, 100.0f, proj);
        // compute view from orbit camera parameters
        float yawR = (float)(camYaw * PI / 180.0);
        float pitchR = (float)(camPitch * PI / 180.0);
        float cx = 0.0f, cy = 0.0f, cz = 0.0f; // look target
        float ex = cx + camDist * cosf(pitchR) * sinf(yawR);
        float ey = cy + camDist * sinf(pitchR);
        float ez = cz + camDist * cosf(pitchR) * cosf(yawR);
        float view[16]; lookAt(ex, ey, ez, cx, cy, cz, 0.0f, 1.0f, 0.0f, view);

        glClearColor(0,0,0,1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(prog);
        glUniformMatrix4fv(locProj,1,GL_FALSE,proj);
        glUniformMatrix4fv(locView,1,GL_FALSE,view);
        glUniform3f(locLight, 1.0f, 2.0f, 2.0f);
        glUniform3f(locViewPos, ex, ey, ez);
        // set fog uniforms (use sky average if available)
        if (haveSky) {
            glUniform3f(glGetUniformLocation(prog, "uFogColor"), skyAvgR, skyAvgG, skyAvgB);
            glUniform1f(glGetUniformLocation(prog, "uFogDensity"), 0.002f); // Highly reduced fog density
            glClearColor(skyAvgR, skyAvgG, skyAvgB, 1.0f);
        } else {
            glUniform3f(glGetUniformLocation(prog, "uFogColor"), 0.0f, 0.0f, 0.0f);
            glUniform1f(glGetUniformLocation(prog, "uFogDensity"), 0.001f);
            glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        }

        // --- Render Sky Sphere ---
        if (skyTexture != 0) {
            glDepthMask(GL_FALSE);
            glUniform1i(locIsSky, 1);
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, skyTexture);
            glUniform1i(locSkyTex, 2);
            
            float skyModel[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
            float skyScale = 100.0f; // Increased scale
            skyModel[0] = skyScale; skyModel[5] = skyScale; skyModel[10] = skyScale;
            skyModel[12] = ex; skyModel[13] = ey; skyModel[14] = ez; // centered on camera
            glUniformMatrix4fv(locModel, 1, GL_FALSE, skyModel);
            
            glBindVertexArray(VAO);
            glDrawElements(GL_TRIANGLES, (GLsizei)idx.size(), GL_UNSIGNED_INT, 0);
            glBindVertexArray(0);
            glDepthMask(GL_TRUE);
            glUniform1i(locIsSky, 0);
        }

        // --- Render Flat Brown Ground Plane ---
        float groundModel[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
        glUniformMatrix4fv(locModel, 1, GL_FALSE, groundModel);
        glUniform3f(locColor, 0.3f, 0.25f, 0.15f); // Brown
        glUniform1i(locUseTex, 0);
        glBindVertexArray(groundVAO);
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);

        // bind terrain textures if present
        bool haveTerrainTex = (terrainAlbedoTex != 0);
        glUniform1i(locUseTex, haveTerrainTex ? 1 : 0);
        if (haveTerrainTex) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, terrainAlbedoTex);
            glUniform1i(locAlbedo, 0);
        }
        if (terrainNormalTex) {
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, terrainNormalTex);
            glUniform1i(locNormal, 1);
        }
        // terrain bounds (xMin,xMax,zMin,zMax)
        glUniform4f(locBounds, xMin, xMax, zMin, zMax);

        // Draw terrain (cliff + ground)
        float terrainModel[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
        glUniformMatrix4fv(locModel,1,GL_FALSE,terrainModel);
        glUniform3f(locColor, 0.45f, 0.35f, 0.18f); // earthy color
        glBindVertexArray(terrainVAO);
        glDrawElements(GL_TRIANGLES, (GLsizei)terrainIdx.size(), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);

        // Draw sphere at computed projectile position
        // CRITICAL: disable terrain texture and sky so ball renders with its own color
        glUniform1i(locUseTex, 0);
        glUniform1i(locIsSky, 0);
        float model[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
        // scale sphere
        float scale = ballRadius;
        model[0]=scale; model[5]=scale; model[10]=scale;
        model[12]=ballX; model[13]=ballY; model[14]=ballZ;
        // rotate sphere for visual spin around Y
        float rc = cosf(spinAngle*(float)PI/180.0f), rs = sinf(spinAngle*(float)PI/180.0f);
        // apply rotation in-model (multiply rotation to model's upper-left 3x3)
        model[0] = scale * rc; model[2] = scale * rs;
        model[8] = scale * -rs; model[10] = scale * rc;

        glUniformMatrix4fv(locModel,1,GL_FALSE,model);
        glUniform3f(locColor, 0.02f, 0.02f, 0.02f); // Black ball
        glBindVertexArray(VAO);
        glDrawElements(GL_TRIANGLES, (GLsizei)idx.size(), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
