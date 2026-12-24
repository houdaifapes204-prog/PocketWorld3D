#include <jni.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <vector>
#include <cmath>
#include <cstdint>
#include <algorithm>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "PocketWorld", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "PocketWorld", __VA_ARGS__)

namespace {
struct V { float x,y,z,nx,ny,nz,r,g,b; };
GLuint program=0, terrainVbo=0, forestVbo=0;
GLint mvpLoc=-1, lightLoc=-1, eyeLoc=-1;
GLsizei terrainCount=0, forestCount=0;
int viewW=1, viewH=1;
float playerX=0.f, playerZ=0.f, yaw=0.f, pitch=0.18f;
float lastTouchX=0.f, lastTouchY=0.f;
bool touching=false;
float clockSec=0.f;
constexpr float PI=3.1415926535f;

float terrainHeight(float x,float z) {
    return 0.65f*std::sin(x*0.075f)*std::cos(z*0.061f)
         + 0.28f*std::sin((x+z)*0.12f)
         + 0.12f*std::cos(z*0.23f);
}
void normalAt(float x,float z,float &nx,float &ny,float &nz) {
    const float e=0.12f;
    float dx=(terrainHeight(x+e,z)-terrainHeight(x-e,z))/(2.f*e);
    float dz=(terrainHeight(x,z+e)-terrainHeight(x,z-e))/(2.f*e);
    nx=-dx; ny=1.f; nz=-dz;
    float l=std::sqrt(nx*nx+ny*ny+nz*nz); nx/=l; ny/=l; nz/=l;
}
uint32_t hash2(int x,int z) {
    uint32_t h=(uint32_t)(x*374761393u+z*668265263u);
    h=(h^(h>>13))*1274126177u; return h^(h>>16);
}
void vertex(std::vector<V>& out,float x,float y,float z,float nx,float ny,float nz,float r,float g,float b) {
    out.push_back({x,y,z,nx,ny,nz,r,g,b});
}
void tri(std::vector<V>& out,const V&a,const V&b,const V&c) {
    out.push_back(a); out.push_back(b); out.push_back(c);
}
V makeV(float x,float y,float z,float r,float g,float b) {
    float nx,ny,nz; normalAt(x,z,nx,ny,nz);
    return {x,y,z,nx,ny,nz,r,g,b};
}
void addTree(std::vector<V>& out,float x,float z,float scale) {
    float base=terrainHeight(x,z);
    const int sides=7;
    // Warm, narrow trunk.
    for(int i=0;i<sides;i++) {
        float a0=2*PI*i/sides, a1=2*PI*(i+1)/sides;
        float x0=x+std::cos(a0)*0.13f*scale, z0=z+std::sin(a0)*0.13f*scale;
        float x1=x+std::cos(a1)*0.13f*scale, z1=z+std::sin(a1)*0.13f*scale;
        V p0=makeV(x0,base,z0,0.25f,0.15f,0.085f), p1=makeV(x1,base,z1,0.25f,0.15f,0.085f);
        V q0=makeV(x0,base+1.65f*scale,z0,0.34f,0.21f,0.12f), q1=makeV(x1,base+1.65f*scale,z1,0.34f,0.21f,0.12f);
        tri(out,p0,p1,q1); tri(out,p0,q1,q0);
    }
    // Three layered crowns create a fuller silhouette without textures.
    for(int layer=0;layer<3;layer++) {
        float y=base+(1.05f+layer*0.67f)*scale;
        float radius=(0.95f-layer*0.20f)*scale;
        float tipY=y+1.75f*scale;
        for(int i=0;i<sides;i++) {
            float a0=2*PI*i/sides, a1=2*PI*(i+1)/sides;
            float x0=x+std::cos(a0)*radius, z0=z+std::sin(a0)*radius;
            float x1=x+std::cos(a1)*radius, z1=z+std::sin(a1)*radius;
            float shade=0.78f+0.08f*std::sin(a0*3.f+layer);
            V p0=makeV(x0,y,z0,0.075f*shade,0.29f*shade,0.105f*shade);
            V p1=makeV(x1,y,z1,0.075f*shade,0.29f*shade,0.105f*shade);
            V tip=makeV(x,tipY,z,0.11f,0.37f,0.14f);
            tri(out,p0,p1,tip);
        }
    }
}
GLuint compileShader(GLenum type,const char*src) {
    GLuint s=glCreateShader(type); glShaderSource(s,1,&src,nullptr); glCompileShader(s);
    GLint ok=0; glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(!ok){ char log[1024]; glGetShaderInfoLog(s,sizeof(log),nullptr,log); LOGE("Shader: %s",log); glDeleteShader(s); return 0; }
    return s;
}
bool makeProgram() {
    const char*vs=R"(#version 300 es
    precision highp float;
    layout(location=0) in vec3 aPos;
    layout(location=1) in vec3 aNormal;
    layout(location=2) in vec3 aColor;
    uniform mat4 uMVP;
    out vec3 vColor; out vec3 vNormal; out float vDistance;
    uniform vec3 uEye;
    void main(){ vec4 world=vec4(aPos,1.0); gl_Position=uMVP*world; vColor=aColor; vNormal=aNormal; vDistance=distance(aPos,uEye); })";
    const char*fs=R"(#version 300 es
    precision mediump float;
    in vec3 vColor; in vec3 vNormal; in float vDistance;
    uniform vec3 uLightDir;
    out vec4 fragColor;
    void main(){
      float diffuse=max(dot(normalize(vNormal),normalize(-uLightDir)),0.0);
      float light=0.48+0.62*diffuse;
      vec3 color=vColor*light;
      float fog=clamp((vDistance-30.0)/90.0,0.0,0.78);
      vec3 sky=vec3(0.48,0.67,0.77);
      fragColor=vec4(mix(color,sky,fog),1.0);
    })";
    GLuint v=compileShader(GL_VERTEX_SHADER,vs), f=compileShader(GL_FRAGMENT_SHADER,fs);
    if(!v||!f) return false;
    program=glCreateProgram(); glAttachShader(program,v); glAttachShader(program,f); glLinkProgram(program);
    glDeleteShader(v); glDeleteShader(f);
    GLint ok=0; glGetProgramiv(program,GL_LINK_STATUS,&ok);
    if(!ok){char log[1024];glGetProgramInfoLog(program,sizeof(log),nullptr,log);LOGE("Link: %s",log);return false;}
    mvpLoc=glGetUniformLocation(program,"uMVP"); lightLoc=glGetUniformLocation(program,"uLightDir"); eyeLoc=glGetUniformLocation(program,"uEye");
    return true;
}
void uploadMesh(const std::vector<V>& data,GLuint &buffer,GLsizei &count) {
    count=(GLsizei)data.size(); glGenBuffers(1,&buffer); glBindBuffer(GL_ARRAY_BUFFER,buffer);
    glBufferData(GL_ARRAY_BUFFER,data.size()*sizeof(V),data.data(),GL_STATIC_DRAW);
}
void bindMesh(GLuint buffer) {
    glBindBuffer(GL_ARRAY_BUFFER,buffer);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(V),(void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(V),(void*)(3*sizeof(float)));
    glEnableVertexAttribArray(2); glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,sizeof(V),(void*)(6*sizeof(float)));
}
void multiply(float*out,const float*a,const float*b) {
    for(int c=0;c<4;c++) for(int r=0;r<4;r++) out[c*4+r]=a[0*4+r]*b[c*4+0]+a[1*4+r]*b[c*4+1]+a[2*4+r]*b[c*4+2]+a[3*4+r]*b[c*4+3];
}
void perspective(float*m,float fovy,float aspect,float nearZ,float farZ) {
    for(int i=0;i<16;i++)m[i]=0;
    float f=1.f/std::tan(fovy*0.5f); m[0]=f/aspect;m[5]=f;m[10]=(farZ+nearZ)/(nearZ-farZ);m[11]=-1;m[14]=(2*farZ*nearZ)/(nearZ-farZ);
}
void lookAt(float*m,float ex,float ey,float ez,float cx,float cy,float cz) {
    float fx=cx-ex,fy=cy-ey,fz=cz-ez,fl=std::sqrt(fx*fx+fy*fy+fz*fz);fx/=fl;fy/=fl;fz/=fl;
    float sx=fy*0.f-fz*1.f, sy=fz*0.f-fx*0.f, sz=fx*1.f-fy*0.f;
    float sl=std::sqrt(sx*sx+sy*sy+sz*sz);sx/=sl;sy/=sl;sz/=sl;
    float ux=sy*fz-sz*fy,uy=sz*fx-sx*fz,uz=sx*fy-sy*fx;
    m[0]=sx;m[1]=ux;m[2]=-fx;m[3]=0;
    m[4]=sy;m[5]=uy;m[6]=-fy;m[7]=0;
    m[8]=sz;m[9]=uz;m[10]=-fz;m[11]=0;
    m[12]=-(sx*ex+sy*ey+sz*ez);m[13]=-(ux*ex+uy*ey+uz*ez);m[14]=(fx*ex+fy*ey+fz*ez);m[15]=1;
}
void buildWorld() {
    std::vector<V> ground; const int n=100; const float half=62.f;
    ground.reserve(n*n*6);
    for(int iz=0;iz<n;iz++) for(int ix=0;ix<n;ix++) {
        float x0=-half+2*half*ix/n, x1=-half+2*half*(ix+1)/n;
        float z0=-half+2*half*iz/n, z1=-half+2*half*(iz+1)/n;
        auto point=[](float x,float z){
            float h=terrainHeight(x,z);
            float pathX=std::sin(z*0.035f)*3.0f;
            float r,g,b;
            if(std::fabs(x-pathX)<1.15f){r=.43f;g=.34f;b=.23f;}
            else if(h>0.48f){r=.30f;g=.34f;b=.22f;}
            else {r=.16f;g=.34f;b=.17f;}
            float nx,ny,nz;normalAt(x,z,nx,ny,nz);
            return V{x,h,z,nx,ny,nz,r,g,b};
        };
        V a=point(x0,z0),b=point(x1,z0),c=point(x0,z1),d=point(x1,z1);
        tri(ground,a,c,b); tri(ground,b,c,d);
    }
    uploadMesh(ground,terrainVbo,terrainCount);
    std::vector<V> trees;
    for(int z=-11;z<=11;z++) for(int x=-11;x<=11;x++) {
        uint32_t h=hash2(x,z);
        if((h%100)<23) continue;
        float px=x*4.9f+((h&255)/255.f-0.5f)*2.2f;
        float pz=z*4.9f+(((h>>8)&255)/255.f-0.5f)*2.2f;
        if(std::fabs(px)<3.2f && pz>-13.f && pz<12.f) continue;
        float s=.72f+((h>>16)&255)/255.f*.62f;
        addTree(trees,px,pz,s);
    }
    uploadMesh(trees,forestVbo,forestCount);
}
}

extern "C" JNIEXPORT void JNICALL
Java_com_pocketworld3d_MainActivity_nativeInit(JNIEnv*,jclass) {
    if(program) glDeleteProgram(program);
    if(terrainVbo) glDeleteBuffers(1,&terrainVbo);
    if(forestVbo) glDeleteBuffers(1,&forestVbo);
    program=0;terrainVbo=forestVbo=0;
    const char*version=(const char*)glGetString(GL_VERSION);
    LOGI("OpenGL: %s",version?version:"unknown");
    if(!makeProgram()){LOGE("Unable to create GLES program");return;}
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDisable(GL_CULL_FACE);
    glClearColor(.48f,.67f,.77f,1.f);
    buildWorld();
}
extern "C" JNIEXPORT void JNICALL
Java_com_pocketworld3d_MainActivity_nativeResize(JNIEnv*,jclass,jint w,jint h) {
    viewW=std::max(1,(int)w);viewH=std::max(1,(int)h);glViewport(0,0,viewW,viewH);
}
extern "C" JNIEXPORT void JNICALL
Java_com_pocketworld3d_MainActivity_nativeTouch(JNIEnv*,jclass,jfloat dx,jfloat dy,jint action) {
    if(action==0){touching=true;lastTouchX=lastTouchY=0.f;return;}
    if(action==2){touching=false;return;}
    if(action==1 && touching){
        yaw-=dx*4.6f;
        float step=std::clamp(-dy*48.f,-2.5f,2.5f);
        playerX+=std::sin(yaw)*step;
        playerZ-=std::cos(yaw)*step;
        playerX=std::clamp(playerX,-48.f,48.f);playerZ=std::clamp(playerZ,-48.f,48.f);
    }
}
extern "C" JNIEXPORT void JNICALL
Java_com_pocketworld3d_MainActivity_nativeRender(JNIEnv*,jclass,jfloat dt) {
    if(!program)return;
    clockSec+=std::max(0.f,dt);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    float ground=terrainHeight(playerX,playerZ);
    float ex=playerX-std::sin(yaw)*8.2f, ey=ground+4.3f+pitch, ez=playerZ+std::cos(yaw)*8.2f;
    float view[16],proj[16],mvp[16];lookAt(view,ex,ey,ez,playerX,ground+1.15f,playerZ);
    perspective(proj,0.94f,(float)viewW/(float)viewH,.1f,180.f);multiply(mvp,proj,view);
    glUseProgram(program);glUniformMatrix4fv(mvpLoc,1,GL_FALSE,mvp);
    glUniform3f(lightLoc,-.38f,-.82f,-.31f);glUniform3f(eyeLoc,ex,ey,ez);
    bindMesh(terrainVbo);glDrawArrays(GL_TRIANGLES,0,terrainCount);
    bindMesh(forestVbo);glDrawArrays(GL_TRIANGLES,0,forestCount);
    glDisableVertexAttribArray(0);glDisableVertexAttribArray(1);glDisableVertexAttribArray(2);
}
