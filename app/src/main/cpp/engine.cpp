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
struct Chunk { int x,z; GLuint ground=0, forest=0; GLsizei groundCount=0, forestCount=0; };
std::vector<Chunk> chunks;
GLuint program=0;
GLint mvpLoc=-1, lightLoc=-1, eyeLoc=-1;
int viewW=1, viewH=1;
float playerX=0.f, playerZ=0.f, yaw=0.f;
constexpr float PI=3.1415926535f, CHUNK_SIZE=32.f;

float terrainHeight(float x,float z) {
    return .65f*std::sin(x*.075f)*std::cos(z*.061f)
         + .28f*std::sin((x+z)*.12f) + .12f*std::cos(z*.23f);
}
void normalAt(float x,float z,float &nx,float &ny,float &nz) {
    const float e=.12f;
    float dx=(terrainHeight(x+e,z)-terrainHeight(x-e,z))/(2.f*e);
    float dz=(terrainHeight(x,z+e)-terrainHeight(x,z-e))/(2.f*e);
    nx=-dx; ny=1.f; nz=-dz;
    float l=std::sqrt(nx*nx+ny*ny+nz*nz); nx/=l; ny/=l; nz/=l;
}
uint32_t hash2(int x,int z) {
    uint32_t h=(uint32_t)x*374761393u+(uint32_t)z*668265263u;
    h=(h^(h>>13))*1274126177u; return h^(h>>16);
}
bool blockedByTree(float x,float z) {
    const int cx=(int)std::floor(x/CHUNK_SIZE);
    const int cz=(int)std::floor(z/CHUNK_SIZE);
    for(int cz0=cz-1;cz0<=cz+1;cz0++) for(int cx0=cx-1;cx0<=cx+1;cx0++) {
        for(int gz=0;gz<4;gz++) for(int gx=0;gx<4;gx++) {
            const int worldGX=cx0*4+gx, worldGZ=cz0*4+gz;
            const uint32_t h=hash2(worldGX,worldGZ);
            if(h%100<28) continue;
            const float tx=cx0*CHUNK_SIZE+4.f+gx*7.7f+((h&255)/255.f-.5f)*2.2f;
            const float tz=cz0*CHUNK_SIZE+4.f+gz*7.7f+(((h>>8)&255)/255.f-.5f)*2.2f;
            if(std::fabs(tx-std::sin(tz*.035f)*3.f)<3.3f) continue;
            const float dx=x-tx,dz=z-tz;
            if(dx*dx+dz*dz<.55f*.55f) return true;
        }
    }
    return false;
}
void tri(std::vector<V>&o,const V&a,const V&b,const V&c){o.push_back(a);o.push_back(b);o.push_back(c);}
V point(float x,float y,float z,float r,float g,float b) {
    float nx,ny,nz;normalAt(x,z,nx,ny,nz);return{x,y,z,nx,ny,nz,r,g,b};
}
void addTree(std::vector<V>&o,float x,float z,float scale) {
    float base=terrainHeight(x,z); const int sides=7;
    for(int i=0;i<sides;i++){
        float a=2*PI*i/sides,b=2*PI*(i+1)/sides;
        float x0=x+std::cos(a)*.12f*scale,z0=z+std::sin(a)*.12f*scale;
        float x1=x+std::cos(b)*.12f*scale,z1=z+std::sin(b)*.12f*scale;
        V p0=point(x0,base,z0,.25f,.15f,.085f),p1=point(x1,base,z1,.25f,.15f,.085f);
        V q0=point(x0,base+1.55f*scale,z0,.34f,.21f,.12f),q1=point(x1,base+1.55f*scale,z1,.34f,.21f,.12f);
        tri(o,p0,p1,q1);tri(o,p0,q1,q0);
    }
    for(int layer=0;layer<3;layer++){
        float y=base+(1.0f+layer*.62f)*scale, radius=(.9f-layer*.18f)*scale;
        for(int i=0;i<sides;i++){
            float a=2*PI*i/sides,b=2*PI*(i+1)/sides;
            V p0=point(x+std::cos(a)*radius,y,z+std::sin(a)*radius,.075f,.29f,.105f);
            V p1=point(x+std::cos(b)*radius,y,z+std::sin(b)*radius,.075f,.29f,.105f);
            V tip=point(x,y+1.65f*scale,z,.11f,.37f,.14f);tri(o,p0,p1,tip);
        }
    }
}
GLuint compileShader(GLenum type,const char*src){
    GLuint s=glCreateShader(type);glShaderSource(s,1,&src,nullptr);glCompileShader(s);GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(!ok){char log[1024];glGetShaderInfoLog(s,sizeof(log),nullptr,log);LOGE("Shader compile: %s",log);glDeleteShader(s);return 0;}return s;
}
bool makeProgram(){
    const char*vs=R"(#version 300 es
    precision highp float; layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNormal; layout(location=2) in vec3 aColor;
    uniform mat4 uMVP; uniform vec3 uEye; out vec3 vColor; out vec3 vNormal; out float vDistance;
    void main(){gl_Position=uMVP*vec4(aPos,1.0);vColor=aColor;vNormal=aNormal;vDistance=distance(aPos,uEye);})";
    const char*fs=R"(#version 300 es
    precision mediump float; in vec3 vColor;in vec3 vNormal;in float vDistance;uniform vec3 uLightDir;out vec4 fragColor;
    void main(){float d=max(dot(normalize(vNormal),normalize(-uLightDir)),0.0);vec3 c=vColor*(.48+.62*d);
    float fog=clamp((vDistance-28.0)/92.0,0.0,.82);fragColor=vec4(mix(c,vec3(.48,.67,.77),fog),1.0);})";
    GLuint v=compileShader(GL_VERTEX_SHADER,vs),f=compileShader(GL_FRAGMENT_SHADER,fs);if(!v||!f)return false;
    program=glCreateProgram();glAttachShader(program,v);glAttachShader(program,f);glLinkProgram(program);glDeleteShader(v);glDeleteShader(f);
    GLint ok=0;glGetProgramiv(program,GL_LINK_STATUS,&ok);if(!ok){char log[1024];glGetProgramInfoLog(program,sizeof(log),nullptr,log);LOGE("Program link: %s",log);return false;}
    mvpLoc=glGetUniformLocation(program,"uMVP");lightLoc=glGetUniformLocation(program,"uLightDir");eyeLoc=glGetUniformLocation(program,"uEye");return true;
}
void upload(const std::vector<V>&data,GLuint&buffer,GLsizei&count){
    count=(GLsizei)data.size();glGenBuffers(1,&buffer);glBindBuffer(GL_ARRAY_BUFFER,buffer);glBufferData(GL_ARRAY_BUFFER,data.size()*sizeof(V),data.data(),GL_STATIC_DRAW);
}
void buildChunk(Chunk&c,int detail){
    std::vector<V> ground;ground.reserve(detail*detail*6);
    float x0=c.x*CHUNK_SIZE,z0=c.z*CHUNK_SIZE,step=CHUNK_SIZE/detail;
    for(int iz=0;iz<detail;iz++)for(int ix=0;ix<detail;ix++){
        float ax=x0+ix*step,bx=ax+step,az=z0+iz*step,bz=az+step;
        auto sample=[](float x,float z){
            float h=terrainHeight(x,z),path=std::sin(z*.035f)*3.f;float r,g,b;
            if(std::fabs(x-path)<1.15f){r=.43f;g=.34f;b=.23f;}
            else if(h>.48f){r=.30f;g=.34f;b=.22f;}
            else{r=.16f;g=.34f;b=.17f;}
            return point(x,h,z,r,g,b);
        };
        V a=sample(ax,az),b=sample(bx,az),d=sample(bx,bz),e=sample(ax,bz);
        tri(ground,a,e,b);tri(ground,b,e,d);
    }
    upload(ground,c.ground,c.groundCount);
    std::vector<V> forest;
    for(int gz=0;gz<4;gz++)for(int gx=0;gx<4;gx++){
        int worldGX=c.x*4+gx,worldGZ=c.z*4+gz;uint32_t h=hash2(worldGX,worldGZ);
        if(h%100<28)continue;
        float x=x0+4.f+gx*7.7f+((h&255)/255.f-.5f)*2.2f;
        float z=z0+4.f+gz*7.7f+(((h>>8)&255)/255.f-.5f)*2.2f;
        if(std::fabs(x-std::sin(z*.035f)*3.f)<3.3f)continue;
        float scale=.72f+((h>>16)&255)/255.f*.58f;addTree(forest,x,z,scale);
    }
    upload(forest,c.forest,c.forestCount);
}
void ensureChunks(){
    const int cx=(int)std::floor(playerX/CHUNK_SIZE);
    const int cz=(int)std::floor(playerZ/CHUNK_SIZE);

    // Release chunks outside the 3x3 active window before allocating replacements.
    for(size_t i=0;i<chunks.size();){
        if(std::abs(chunks[i].x-cx)>1||std::abs(chunks[i].z-cz)>1){
            glDeleteBuffers(1,&chunks[i].ground);
            glDeleteBuffers(1,&chunks[i].forest);
            LOGI("Released world chunk %d,%d",chunks[i].x,chunks[i].z);
            chunks.erase(chunks.begin()+i);
        }else ++i;
    }

    // Build at most one missing chunk per frame. This avoids a large first-frame
    // stall and spreads replacement work across frames while the player walks.
    static const int offsets[9][2] = {
        {0,0}, {0,-1}, {1,0}, {0,1}, {-1,0},
        {1,-1}, {1,1}, {-1,1}, {-1,-1}
    };
    for(const auto &offset : offsets){
        const int x=cx+offset[0], z=cz+offset[1];
        bool found=false;
        for(const auto &chunk : chunks){
            if(chunk.x==x && chunk.z==z){found=true;break;}
        }
        if(!found){
            Chunk chunk{};
            chunk.x=x; chunk.z=z;
            buildChunk(chunk,(offset[0]==0 && offset[1]==0)?24:14);
            chunks.push_back(chunk);
            LOGI("Loaded world chunk %d,%d (active=%d)",x,z,(int)chunks.size());
            break;
        }
    }
}
void bindMesh(GLuint b){
    glBindBuffer(GL_ARRAY_BUFFER,b);glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(V),(void*)0);
    glEnableVertexAttribArray(1);glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(V),(void*)(3*sizeof(float)));
    glEnableVertexAttribArray(2);glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,sizeof(V),(void*)(6*sizeof(float)));
}
void multiply(float*out,const float*a,const float*b){
    for(int c=0;c<4;c++)for(int r=0;r<4;r++)out[c*4+r]=a[r]*b[c*4]+a[4+r]*b[c*4+1]+a[8+r]*b[c*4+2]+a[12+r]*b[c*4+3];
}
void perspective(float*m,float fovy,float aspect,float n,float f){
    for(int i=0;i<16;i++)m[i]=0;float q=1.f/std::tan(fovy*.5f);m[0]=q/aspect;m[5]=q;m[10]=(f+n)/(n-f);m[11]=-1;m[14]=(2*f*n)/(n-f);
}
void lookAt(float*m,float ex,float ey,float ez,float cx,float cy,float cz){
    float fx=cx-ex,fy=cy-ey,fz=cz-ez,l=std::sqrt(fx*fx+fy*fy+fz*fz);fx/=l;fy/=l;fz/=l;
    float sx=-fz,sy=0,sz=fx;l=std::sqrt(sx*sx+sy*sy+sz*sz);sx/=l;sy/=l;sz/=l;
    float ux=sy*fz-sz*fy,uy=sz*fx-sx*fz,uz=sx*fy-sy*fx;
    m[0]=sx;m[1]=ux;m[2]=-fx;m[3]=0;m[4]=sy;m[5]=uy;m[6]=-fy;m[7]=0;m[8]=sz;m[9]=uz;m[10]=-fz;m[11]=0;
    m[12]=-(sx*ex+sy*ey+sz*ez);m[13]=-(ux*ex+uy*ey+uz*ez);m[14]=fx*ex+fy*ey+fz*ez;m[15]=1;
}
}

extern "C" JNIEXPORT void JNICALL Java_com_pocketworld3d_MainActivity_nativeInit(JNIEnv*,jclass){
    for(auto&c:chunks){glDeleteBuffers(1,&c.ground);glDeleteBuffers(1,&c.forest);}chunks.clear();
    if(program)glDeleteProgram(program);program=0;
    const char*version=(const char*)glGetString(GL_VERSION);LOGI("OpenGL device: %s",version?version:"unknown");
    if(!makeProgram()){LOGE("Could not initialize GLES renderer");return;}
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDisable(GL_CULL_FACE);glClearColor(.48f,.67f,.77f,1.f);
    ensureChunks();
}
extern "C" JNIEXPORT void JNICALL Java_com_pocketworld3d_MainActivity_nativeResize(JNIEnv*,jclass,jint w,jint h){
    viewW=std::max(1,(int)w);viewH=std::max(1,(int)h);glViewport(0,0,viewW,viewH);
}
extern "C" JNIEXPORT void JNICALL Java_com_pocketworld3d_MainActivity_nativeTouch(JNIEnv*,jclass,jfloat dx,jfloat dy,jint action){
    if(action==1){
        yaw-=dx*4.6f;
        const float step=std::clamp(-dy*48.f,-2.5f,2.5f);
        const float nextX=std::clamp(playerX+std::sin(yaw)*step,-100000.f,100000.f);
        const float nextZ=std::clamp(playerZ-std::cos(yaw)*step,-100000.f,100000.f);
        // Simple trunk collision keeps the player from walking straight through trees.
        if(!blockedByTree(nextX,nextZ)){playerX=nextX;playerZ=nextZ;}
    }
}
extern "C" JNIEXPORT void JNICALL Java_com_pocketworld3d_MainActivity_nativeRender(JNIEnv*,jclass,jfloat){
    if(!program)return;ensureChunks();glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    float ground=terrainHeight(playerX,playerZ),ex=playerX-std::sin(yaw)*8.2f,ey=ground+4.3f,ez=playerZ+std::cos(yaw)*8.2f;
    float view[16],proj[16],mvp[16];lookAt(view,ex,ey,ez,playerX,ground+1.15f,playerZ);
    perspective(proj,.94f,(float)viewW/(float)viewH,.1f,150.f);multiply(mvp,proj,view);
    glUseProgram(program);glUniformMatrix4fv(mvpLoc,1,GL_FALSE,mvp);glUniform3f(lightLoc,-.38f,-.82f,-.31f);glUniform3f(eyeLoc,ex,ey,ez);
    for(const auto&c:chunks){bindMesh(c.ground);glDrawArrays(GL_TRIANGLES,0,c.groundCount);bindMesh(c.forest);glDrawArrays(GL_TRIANGLES,0,c.forestCount);}
    glDisableVertexAttribArray(0);glDisableVertexAttribArray(1);glDisableVertexAttribArray(2);
}
