#include <jni.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <android/asset_manager_jni.h>
#include <vector>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <cstddef>
#include <utility>
#include <mutex>
#include "world_assets.hpp"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "PocketWorld", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "PocketWorld", __VA_ARGS__)

namespace {
using pw::V;
using pw::ModelAsset;
using pw::ModelPart;

enum ModelId {
    M_PINE=0, M_PINE_TALL, M_BROADLEAF, M_ROCK, M_ROCK_LARGE,
    M_BUSH, M_GRASS, M_REEDS, M_HOUSE, M_BARN, M_BRIDGE,
    M_WATERFALL, M_POND, M_CABIN, M_STORE, M_WINDMILL, M_FARM_GATE, M_STONE_BRIDGE, M_CASTLE,
    M_MEDIEVAL_HOUSE, M_INN, M_BELL_TOWER, M_MARKET_STAND, M_WELL, M_CART, M_COUNT
};
const char* MODEL_PATHS[M_COUNT]={
    "models/pine_tree.glb","models/pine_tree_tall.glb","models/broadleaf_tree.glb",
    "models/rock.glb","models/rock_large.glb","models/bush_green.glb",
    "models/grass_tuft_green.glb","models/reeds.glb","models/small_farmhouse.glb",
    "models/barn.glb","models/wooden_bridge.glb","models/waterfall.glb",
    "models/pond_with_pier.glb","models/country_cabin.glb","models/old_general_store.glb",
    "models/farm_windmill.glb","models/farm_gate.glb","models/stone_arch_bridge.glb",nullptr,
    "models/medieval_house.glb","models/medieval_inn.glb","models/bell_tower.glb",
    "models/market_stand.glb","models/village_well.glb","models/wooden_cart.glb"
};
struct Prop {
    int model=0;
    float x=0.f,z=0.f,rotation=0.f,scale=1.f,yOffset=0.f,radius=0.f;
};
struct Chunk {
    int x=0,z=0;
    GLuint ground=0,water=0,grass=0;
    GLsizei groundCount=0,waterCount=0,grassCount=0;
    std::vector<Prop> props;
};
std::vector<Chunk> chunks;
ModelAsset worldModels[M_COUNT];
pw::CharacterAsset playerCharacter;
GLuint boneBuffer=0;
AAssetManager* assetManager=nullptr;
GLuint program=0,playerBuffer=0,groundTexture=0;
GLuint skyProgram=0,oceanBuffer=0;
GLsizei oceanCount=0;
GLint skyTimeLoc=-1,skyResolutionLoc=-1,vegetationLoc=-1;
bool simpleRenderer=false;
GLsizei playerCount=0;
GLint mvpLoc=-1,modelLoc=-1,lightLoc=-1,eyeLoc=-1;
GLint useTextureLoc=-1,waterLoc=-1,timeLoc=-1,albedoLoc=-1,skinnedLoc=-1,bonePaletteLoc=-1;
float characterTime=0.f;
int previousLocomotionClip=-1;
int viewW=1,viewH=1;
float playerX=0.f,playerZ=0.f,yaw=0.f,yawTarget=0.f,playerFacingYaw=0.f,cameraPitch=.30f,cameraPitchTarget=.30f;
float velocityX=0.f,velocityZ=0.f,jumpY=0.f,jumpVelocity=0.f,animationTime=0.f;
std::mutex inputMutex;
float moveStickX=0.f,moveStickY=0.f,lookPendingX=0.f,lookPendingY=0.f;
bool sprintRequested=false,qualityRequestPending=false,qualityRequested=false,blockHeld=false;
bool jumpRequestPending=false,resetRequestPending=false;
bool attackRequestPending=false,rollRequestPending=false;
enum PlayerAction { ACTION_NONE=0, ACTION_JUMP=1, ACTION_ATTACK=2, ACTION_ROLL=3, ACTION_BLOCK=4 };
PlayerAction playerAction=ACTION_NONE;
float playerActionTime=0.f,playerActionDuration=0.f,rollFacingYaw=0.f;
std::vector<float> poseBlendTranslation,poseBlendRotation,poseBlendScale;
float poseBlendElapsed=0.f;
bool poseBlendActive=false;
int previousPoseAction=-1;
int attackVariant=0,activeAttackClip=-1;
bool highQuality=false,sprintActiveFrame=false;
float worldTime=0.f;
constexpr float PI=3.1415926535f,CHUNK_SIZE=32.f;

float riverCenter(float z){return std::sin(z*.035f)*3.f+12.f;}
float mountainMass(float x,float z,float cx,float cz,float sx,float sz){
    const float dx=(x-cx)/sx,dz=(z-cz)/sz;
    const float envelope=std::exp(-1.15f*(dx*dx+dz*dz));
    const float ridge=.72f+.28f*std::fabs(std::sin(x*.23f+std::cos(z*.17f)*2.0f));
    return envelope*ridge;
}
float baseTerrainHeight(float x,float z){
    const float rolling=.78f*std::sin(x*.052f)*std::cos(z*.047f)
        +.42f*std::sin((x+z)*.081f)+.22f*std::cos(z*.15f)
        +.16f*std::sin((x-z)*.21f);
    const float peaks=23.f*mountainMass(x,z,-38.f,-34.f,22.f,20.f)
        +21.f*mountainMass(x,z,37.f,-41.f,23.f,21.f)
        +22.f*mountainMass(x,z,-40.f,39.f,22.f,22.f)
        +24.f*mountainMass(x,z,39.f,39.f,24.f,22.f);
    const float rugged=(std::sin(x*.31f+z*.17f)*std::cos(z*.28f-x*.13f)
        +.45f*std::sin((x+z)*.53f))*std::min(1.f,peaks*.10f);
    return rolling+peaks+rugged;
}
float terrainHeight(float x,float z){
    const float radius=std::sqrt(x*x+z*z);
    float coast=std::clamp((radius-55.f)/17.f,0.f,1.f);
    coast=coast*coast*(3.f-2.f*coast);
    return baseTerrainHeight(x,z)*(1.f-coast)-2.15f*coast;
}
float riverSurface(float x,float z){return terrainHeight(x,z)-.12f;}
void normalAt(float x,float z,float&nx,float&ny,float&nz){
    const float e=.12f;
    const float dx=(terrainHeight(x+e,z)-terrainHeight(x-e,z))/(2.f*e);
    const float dz=(terrainHeight(x,z+e)-terrainHeight(x,z-e))/(2.f*e);
    nx=-dx;ny=1.f;nz=-dz;
    const float len=std::sqrt(nx*nx+ny*ny+nz*nz);nx/=len;ny/=len;nz/=len;
}
uint32_t hash2(int x,int z){
    uint32_t h=(uint32_t)x*374761393u+(uint32_t)z*668265263u;
    h=(h^(h>>13))*1274126177u;return h^(h>>16);
}
void tri(std::vector<V>&o,const V&a,const V&b,const V&c){o.push_back(a);o.push_back(b);o.push_back(c);}
void upload(const std::vector<V>&data,GLuint&buffer,GLsizei&count){
    count=(GLsizei)data.size();
    if(count<=0){buffer=0;return;}
    glGenBuffers(1,&buffer);glBindBuffer(GL_ARRAY_BUFFER,buffer);
    glBufferData(GL_ARRAY_BUFFER,data.size()*sizeof(V),data.data(),GL_STATIC_DRAW);
}
V point(float x,float y,float z,float r,float g,float b){
    float nx,ny,nz;normalAt(x,z,nx,ny,nz);
    return{x,y,z,nx,ny,nz,r,g,b,x*.085f,z*.085f};
}
void addOctahedron(std::vector<V>&out,float cx,float cy,float cz,float rx,float ry,float rz,float cr,float cg,float cb){
    V p[6]={{cx+rx,cy,cz,1,0,0,cr,cg,cb},{cx-rx,cy,cz,-1,0,0,cr,cg,cb},
      {cx,cy+ry,cz,0,1,0,cr,cg,cb},{cx,cy-ry,cz,0,-1,0,cr,cg,cb},
      {cx,cy,cz+rz,0,0,1,cr,cg,cb},{cx,cy,cz-rz,0,0,-1,cr,cg,cb}};
    const int faces[8][3]={{0,2,4},{4,2,1},{1,2,5},{5,2,0},{4,3,0},{1,3,4},{5,3,1},{0,3,5}};
    for(const auto&face:faces){
        V a=p[face[0]],b=p[face[1]],c=p[face[2]];
        const float ux=b.x-a.x,uy=b.y-a.y,uz=b.z-a.z,vx=c.x-a.x,vy=c.y-a.y,vz=c.z-a.z;
        float nx=uy*vz-uz*vy,ny=uz*vx-ux*vz,nz=ux*vy-uy*vx;
        const float len=std::max(.0001f,std::sqrt(nx*nx+ny*ny+nz*nz));
        a.nx=b.nx=c.nx=nx/len;a.ny=b.ny=c.ny=ny/len;a.nz=b.nz=c.nz=nz/len;
        tri(out,a,b,c);
    }
}
void buildFallbackPlayer(){
    std::vector<V> mesh;
    addOctahedron(mesh,0,.92f,0,.34f,.47f,.23f,.17f,.25f,.29f);
    addOctahedron(mesh,0,1.55f,0,.22f,.25f,.21f,.70f,.49f,.34f);
    addOctahedron(mesh,0,1.10f,-.22f,.24f,.27f,.055f,.12f,.18f,.20f);
    addOctahedron(mesh,-.22f,.96f,0,.12f,.39f,.13f,.12f,.16f,.22f);
    addOctahedron(mesh,.22f,.96f,0,.12f,.39f,.13f,.12f,.16f,.22f);
    addOctahedron(mesh,-.14f,.34f,0,.13f,.34f,.14f,.16f,.18f,.20f);
    addOctahedron(mesh,.14f,.34f,0,.13f,.34f,.14f,.16f,.18f,.20f);
    addOctahedron(mesh,-.14f,.08f,-.04f,.16f,.10f,.25f,.08f,.09f,.10f);
    addOctahedron(mesh,.14f,.08f,-.04f,.16f,.10f,.25f,.08f,.09f,.10f);
    upload(mesh,playerBuffer,playerCount);
}
GLuint compileShader(GLenum type,const char*src){
    GLuint s=glCreateShader(type);glShaderSource(s,1,&src,nullptr);glCompileShader(s);
    GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(!ok){char log[1024];glGetShaderInfoLog(s,sizeof(log),nullptr,log);LOGE("Shader compile: %s",log);glDeleteShader(s);return 0;}
    return s;
}
GLuint linkProgramFromSources(const char*vsSource,const char*fsSource,const char*label){
    GLuint v=compileShader(GL_VERTEX_SHADER,vsSource),f=compileShader(GL_FRAGMENT_SHADER,fsSource);
    if(!v||!f){if(v)glDeleteShader(v);if(f)glDeleteShader(f);LOGE("%s shader compile failed",label);return 0;}
    GLuint p=glCreateProgram();glAttachShader(p,v);glAttachShader(p,f);
    glBindAttribLocation(p,0,"aPos");glBindAttribLocation(p,1,"aNormal");
    glBindAttribLocation(p,2,"aColor");glBindAttribLocation(p,3,"aUV");
    glBindAttribLocation(p,4,"aJoints");glBindAttribLocation(p,5,"aWeights");
    glLinkProgram(p);
    glDeleteShader(v);glDeleteShader(f);
    GLint ok=0;glGetProgramiv(p,GL_LINK_STATUS,&ok);
    if(!ok){char log[1024];glGetProgramInfoLog(p,sizeof(log),nullptr,log);LOGE("%s program link: %s",label,log);glDeleteProgram(p);return 0;}
    return p;
}
bool makeProgram(){
    simpleRenderer=false;
    const char*vs=R"(#version 300 es
    precision highp float;
    layout(location=0) in vec3 aPos;
    layout(location=1) in vec3 aNormal;
    layout(location=2) in vec3 aColor;
    layout(location=3) in vec2 aUV;
    layout(location=4) in uvec4 aJoints;
    layout(location=5) in vec4 aWeights;
    layout(std140) uniform SkinPalette { mat4 uBones[64]; };
    uniform mat4 uMVP;uniform mat4 uModel;uniform vec3 uEye;uniform int uSkinned;uniform int uWater;uniform int uVegetation;uniform float uTime;
    out vec3 vColor;out vec3 vNormal;out vec3 vWorldPos;out float vDistance;out vec2 vUV;
    void main(){
      mat4 skin=mat4(1.0);
      if(uSkinned==1){
        skin=uBones[aJoints.x]*aWeights.x+uBones[aJoints.y]*aWeights.y+
             uBones[aJoints.z]*aWeights.z+uBones[aJoints.w]*aWeights.w;
      }
      vec3 displaced=aPos;
      if(uWater==1){displaced.y+=sin(aPos.x*0.62+uTime*1.35)*0.045+sin(aPos.z*0.78-uTime*1.08)*0.026;}
      else if(uVegetation==1){
        float sway=sin(uTime*1.65+aPos.x*.83+aPos.z*.67)*.105*aUV.y;
        displaced.x+=sway;
        displaced.z+=cos(uTime*1.22+aPos.x*.51+aPos.z*.91)*.035*aUV.y;
      }
      vec4 local=skin*vec4(displaced,1.0);
      vec4 world=uModel*local;gl_Position=uMVP*local;
      vColor=aColor;vNormal=mat3(uModel*skin)*aNormal;vWorldPos=world.xyz;vDistance=distance(world.xyz,uEye);vUV=aUV;
    })";
    const char*fs=R"(#version 300 es
    precision mediump float;
    in vec3 vColor;in vec3 vNormal;in vec3 vWorldPos;in float vDistance;in vec2 vUV;
    uniform vec3 uLightDir;uniform vec3 uEye;uniform sampler2D uAlbedo;
    uniform int uUseTexture;uniform int uWater;uniform float uTime;
    out vec4 fragColor;
    void main(){
      vec3 N=normalize(vNormal),L=normalize(-uLightDir),V=normalize(uEye-vWorldPos);
      float diffuse=max(dot(N,L),0.0);
      float hemisphere=0.40+0.18*max(N.y,0.0);
      float specular=pow(max(dot(N,normalize(L+V)),0.0),28.0)*0.10;
      vec3 base=vColor;
      if(uUseTexture==1) base*=texture(uAlbedo,vUV).rgb;
      if(uWater==1){
        float wave=sin(vUV.x*22.0+uTime*1.45)+sin(vUV.y*18.0-uTime*1.12);
        float sparkle=pow(max(0.0,sin(vUV.x*37.0+vUV.y*27.0+uTime*2.1)),14.0);
        float edge=1.0-smoothstep(0.0,0.16,min(vUV.y,1.0-vUV.y));
        base=mix(vec3(0.018,0.13,0.20),vec3(0.075,0.38,0.49),0.48+0.12*wave);
        base+=vec3(0.18,0.24,0.23)*sparkle+vec3(0.30,0.42,0.36)*edge*0.42;
        diffuse=max(diffuse,0.62);
      }
      vec3 lit=base*(hemisphere+0.58*diffuse)+vec3(specular);
      float fog=clamp((vDistance-35.0)/100.0,0.0,0.78);
      vec3 sky=vec3(0.49,0.67,0.76);
      fragColor=vec4(mix(lit,sky,fog),1.0);
    })";

    program=linkProgramFromSources(vs,fs,"RIVERBOUND main");
    if(!program){
        LOGE("Trying safe GLES fallback renderer");
        const char*fallbackVS=R"(#version 300 es
        precision highp float;
        layout(location=0) in vec3 aPos;layout(location=1) in vec3 aNormal;
        layout(location=2) in vec3 aColor;layout(location=3) in vec2 aUV;
        layout(location=4) in uvec4 aJoints;layout(location=5) in vec4 aWeights;
        uniform mat4 uMVP;uniform mat4 uModel;uniform vec3 uEye;
        uniform int uWater;uniform float uTime;uniform int uSkinned;
        uniform mat4 uBones[48];
        out vec3 vColor;out vec3 vNormal;out float vDistance;out vec2 vUV;
        void main(){
          vec3 p=aPos;if(uWater==1)p.y+=sin(aPos.x*.62+uTime)*.025;
          mat4 skin=mat4(1.0);
          if(uSkinned==1){
            skin=uBones[aJoints.x]*aWeights.x+uBones[aJoints.y]*aWeights.y+
                 uBones[aJoints.z]*aWeights.z+uBones[aJoints.w]*aWeights.w;
          }
          vec4 local=skin*vec4(p,1.0);vec4 world=uModel*local;
          gl_Position=uMVP*local;vColor=aColor;vNormal=mat3(uModel*skin)*aNormal;
          vDistance=distance(world.xyz,uEye);vUV=aUV;
        })";
        const char*fallbackFS=R"(#version 300 es
        precision mediump float;
        in vec3 vColor;in vec3 vNormal;in float vDistance;in vec2 vUV;
        uniform vec3 uLightDir;uniform sampler2D uAlbedo;uniform int uUseTexture;uniform int uWater;uniform float uTime;
        out vec4 fragColor;
        void main(){
          vec3 base=vColor;if(uUseTexture==1)base*=texture(uAlbedo,vUV).rgb;
          if(uWater==1)base=vec3(.035,.27,.38)+.025*sin(uTime+vUV.x*18.0);
          float light=.48+.58*max(dot(normalize(vNormal),normalize(-uLightDir)),0.0);
          float fog=clamp((vDistance-35.0)/100.0,0.0,.72);
          fragColor=vec4(mix(base*light,vec3(.49,.67,.76),fog),1.0);
        })";
        program=linkProgramFromSources(fallbackVS,fallbackFS,"RIVERBOUND fallback");
        if(program)LOGI("Skin-preserving GLES fallback active (48 matrix uniform palette)");
    }
    // Emergency renderer: deliberately tiny shader for mobile drivers that reject
    // the full skinning shader and the first fallback. It still draws textured GLB
    // environment assets and the complete streamed terrain/water geometry.
    if(!program){
        const char*safeVS=R"(#version 300 es
        precision highp float;
        layout(location=0) in vec3 aPos;
        layout(location=2) in vec3 aColor;
        layout(location=3) in vec2 aUV;
        uniform mat4 uMVP;
        out vec3 vColor;out vec2 vUV;
        void main(){gl_Position=uMVP*vec4(aPos,1.0);vColor=aColor;vUV=aUV;}
        )";
        const char*safeFS=R"(#version 300 es
        precision mediump float;
        in vec3 vColor;in vec2 vUV;
        uniform sampler2D uAlbedo;uniform int uUseTexture;uniform int uWater;uniform float uTime;
        out vec4 fragColor;
        void main(){
          vec3 base=vColor;
          if(uUseTexture==1)base*=texture(uAlbedo,vUV).rgb;
          if(uWater==1){
            float wave=0.5+0.5*sin(vUV.x*18.0+uTime*1.4)*sin(vUV.y*12.0-uTime);
            base=mix(vec3(0.025,0.16,0.23),vec3(0.09,0.43,0.53),wave);
          }
          fragColor=vec4(base,1.0);
        })";
        program=linkProgramFromSources(safeVS,safeFS,"RIVERBOUND emergency GLES3");
        if(program){simpleRenderer=true;LOGI("Emergency GLES3 renderer active");}
    }
    // Last compatibility path: GLSL ES 1.00 shaders on a GLES 3 context.
    if(!program){
        const char*compatVS=R"(attribute vec3 aPos;attribute vec3 aColor;attribute vec2 aUV;
        uniform mat4 uMVP;varying vec3 vColor;varying vec2 vUV;
        void main(){gl_Position=uMVP*vec4(aPos,1.0);vColor=aColor;vUV=aUV;})";
        const char*compatFS=R"(precision mediump float;varying vec3 vColor;varying vec2 vUV;
        uniform sampler2D uAlbedo;uniform int uUseTexture;uniform int uWater;uniform float uTime;
        void main(){vec3 base=vColor;if(uUseTexture==1)base*=texture2D(uAlbedo,vUV).rgb;
        if(uWater==1){float w=0.5+0.5*sin(vUV.x*18.0+uTime)*sin(vUV.y*12.0-uTime);
        base=mix(vec3(0.025,0.16,0.23),vec3(0.09,0.43,0.53),w);}gl_FragColor=vec4(base,1.0);})";
        program=linkProgramFromSources(compatVS,compatFS,"RIVERBOUND GLSL100 compatibility");
        if(program){simpleRenderer=true;LOGI("GLSL ES 1.00 compatibility renderer active");}
    }
    if(!program)return false;
    mvpLoc=glGetUniformLocation(program,"uMVP");modelLoc=glGetUniformLocation(program,"uModel");
    lightLoc=glGetUniformLocation(program,"uLightDir");eyeLoc=glGetUniformLocation(program,"uEye");
    useTextureLoc=glGetUniformLocation(program,"uUseTexture");waterLoc=glGetUniformLocation(program,"uWater");
    skinnedLoc=glGetUniformLocation(program,"uSkinned");
    vegetationLoc=glGetUniformLocation(program,"uVegetation");
    bonePaletteLoc=glGetUniformLocation(program,"uBones[0]");
    const GLuint skinBlock=glGetUniformBlockIndex(program,"SkinPalette");
    if(skinBlock!=GL_INVALID_INDEX)glUniformBlockBinding(program,skinBlock,0);
    timeLoc=glGetUniformLocation(program,"uTime");albedoLoc=glGetUniformLocation(program,"uAlbedo");
    glUseProgram(program);if(albedoLoc>=0)glUniform1i(albedoLoc,0);
    return true;
}
GLuint makeSkyProgram(){
    const char*vs=R"(#version 300 es
    precision highp float;
    out vec2 vUV;
    void main(){
      vec2 p=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));
      vUV=p;
      gl_Position=vec4(p*2.0-1.0,0.0,1.0);
    })";
    const char*fs=R"(#version 300 es
    precision highp float;
    in vec2 vUV;
    uniform vec2 uResolution;
    uniform float uTime;
    out vec4 fragColor;
    float hash21(vec2 p){
      p=fract(p*vec2(123.34,456.21));
      p+=dot(p,p+45.32);
      return fract(p.x*p.y);
    }
    float noise21(vec2 p){
      vec2 i=floor(p),f=fract(p);
      f=f*f*(3.0-2.0*f);
      return mix(mix(hash21(i),hash21(i+vec2(1.0,0.0)),f.x),
                 mix(hash21(i+vec2(0.0,1.0)),hash21(i+vec2(1.0,1.0)),f.x),f.y);
    }
    float fbm(vec2 p){
      float value=0.0,amplitude=.5;
      for(int i=0;i<4;i++){
        value+=amplitude*noise21(p);
        p=p*2.03+vec2(13.7,9.2);
        amplitude*=.5;
      }
      return value;
    }
    void main(){
      vec2 uv=gl_FragCoord.xy/max(uResolution,vec2(1.0));
      float elevation=smoothstep(.04,.98,uv.y);
      vec3 sky=mix(vec3(.68,.81,.91),vec3(.16,.39,.69),elevation);
      float sunGlow=1.0-smoothstep(.0,.72,length((uv-vec2(.78,.77))*vec2(uResolution.x/uResolution.y,1.0)));
      sky+=vec3(.18,.13,.055)*sunGlow*.22;
      vec2 p=vec2(uv.x*uResolution.x/uResolution.y,uv.y)*vec2(2.35,4.3);
      p.x+=uTime*.012;
      float broad=fbm(p);
      float detail=fbm(p*2.15+vec2(5.4,17.1));
      float cloud=smoothstep(.49,.69,broad+detail*.20);
      cloud*=smoothstep(.12,.32,uv.y);
      float shade=smoothstep(.40,.85,detail);
      vec3 cloudColor=mix(vec3(.63,.72,.80),vec3(.99,.995,1.0),shade);
      sky=mix(sky,cloudColor,cloud*.88);
      float haze=1.0-smoothstep(.0,.30,uv.y);
      sky=mix(sky,vec3(.72,.82,.87),haze*.20);
      fragColor=vec4(sky,1.0);
    })";
    GLuint p=linkProgramFromSources(vs,fs,"RIVERBOUND animated sky");
    if(p){
      glUseProgram(p);
      GLint time=glGetUniformLocation(p,"uTime");
      GLint resolution=glGetUniformLocation(p,"uResolution");
      // Store locations for the render loop.
      skyTimeLoc=time;skyResolutionLoc=resolution;
    }
    return p;
}
void buildOcean(){
    std::vector<V> mesh;
    constexpr int detail=48;
    constexpr float extent=180.f;
    const float step=(extent*2.f)/(float)detail;
    mesh.reserve(detail*detail*6);
    for(int iz=0;iz<detail;iz++)for(int ix=0;ix<detail;ix++){
      const float x0=-extent+ix*step,x1=x0+step;
      const float z0=-extent+iz*step,z1=z0+step;
      V a{x0,0.f,z0,0,1,0,1,1,1,x0*.035f,z0*.035f};
      V b{x1,0.f,z0,0,1,0,1,1,1,x1*.035f,z0*.035f};
      V c{x1,0.f,z1,0,1,0,1,1,1,x1*.035f,z1*.035f};
      V d{x0,0.f,z1,0,1,0,1,1,1,x0*.035f,z1*.035f};
      tri(mesh,a,b,c);tri(mesh,a,c,d);
    }
    upload(mesh,oceanBuffer,oceanCount);
}

void makeGroundTexture(){
    constexpr int size=128;
    std::vector<uint8_t> pixels(size*size*3);
    for(int y=0;y<size;y++)for(int x=0;x<size;x++){
        const float n=std::sin(x*.31f)*std::cos(y*.27f)+std::sin((x+y)*.17f)*.55f;
        const int grit=(int)((hash2(x,y)&31u))-15;
        const int i=(y*size+x)*3;
        const uint8_t grain=(uint8_t)std::clamp(205+(int)(n*6.f)+grit,150,255);
        pixels[i]=grain;pixels[i+1]=grain;pixels[i+2]=grain;
    }
    glGenTextures(1,&groundTexture);glBindTexture(GL_TEXTURE_2D,groundTexture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB,size,size,0,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
}
void loadWorldModels(){
    for(int i=0;i<M_COUNT;i++){
        pw::releaseModel(worldModels[i]);
        if(!MODEL_PATHS[i])continue;
        if(!pw::loadModel(assetManager,MODEL_PATHS[i],worldModels[i]))
            LOGE("Environment model unavailable: %s",MODEL_PATHS[i]);
    }
}
void addCastleQuad(std::vector<V>&mesh,const V&a,const V&b,const V&c,const V&d,float r,float g,float bl){
    const float ux=b.x-a.x,uy=b.y-a.y,uz=b.z-a.z,vx=c.x-a.x,vy=c.y-a.y,vz=c.z-a.z;
    float nx=uy*vz-uz*vy,ny=uz*vx-ux*vz,nz=ux*vy-uy*vx;
    const float len=std::max(.0001f,std::sqrt(nx*nx+ny*ny+nz*nz));nx/=len;ny/=len;nz/=len;
    V p[4]={a,b,c,d};for(auto&v:p){v.nx=nx;v.ny=ny;v.nz=nz;v.r=r;v.g=g;v.b=bl;}
    tri(mesh,p[0],p[1],p[2]);tri(mesh,p[0],p[2],p[3]);
}
void addCastleBox(std::vector<V>&m,float x0,float y0,float z0,float x1,float y1,float z1,float r,float g,float b){
    V p000{x0,y0,z0,0,1,0,r,g,b,0,0},p100{x1,y0,z0,0,1,0,r,g,b,0,0};
    V p110{x1,y1,z0,0,1,0,r,g,b,0,0},p010{x0,y1,z0,0,1,0,r,g,b,0,0};
    V p001{x0,y0,z1,0,1,0,r,g,b,0,0},p101{x1,y0,z1,0,1,0,r,g,b,0,0};
    V p111{x1,y1,z1,0,1,0,r,g,b,0,0},p011{x0,y1,z1,0,1,0,r,g,b,0,0};
    addCastleQuad(m,p000,p100,p110,p010,r,g,b);addCastleQuad(m,p101,p001,p011,p111,r,g,b);
    addCastleQuad(m,p001,p000,p010,p011,r,g,b);addCastleQuad(m,p100,p101,p111,p110,r,g,b);
    addCastleQuad(m,p010,p110,p111,p011,r,g,b);addCastleQuad(m,p001,p101,p100,p000,r,g,b);
}
void addCastleCylinder(std::vector<V>&m,float cx,float cz,float radius,float y0,float y1,int sides,float r,float g,float b){
    for(int i=0;i<sides;i++){
        const float a=i*2.f*PI/sides,beta=(i+1)*2.f*PI/sides;
        V p0{cx+std::cos(a)*radius,y0,cz+std::sin(a)*radius,0,1,0,r,g,b,0,0};
        V p1{cx+std::cos(beta)*radius,y0,cz+std::sin(beta)*radius,0,1,0,r,g,b,0,0};
        V p2{p1.x,y1,p1.z,0,1,0,r,g,b,0,0},p3{p0.x,y1,p0.z,0,1,0,r,g,b,0,0};
        addCastleQuad(m,p0,p1,p2,p3,r,g,b);V top{cx,y1,cz,0,1,0,r,g,b,0,0};tri(m,top,p3,p2);
    }
}
void addCastleCone(std::vector<V>&m,float cx,float cz,float radius,float y0,float y1,int sides,float r,float g,float b){
    for(int i=0;i<sides;i++){
        const float a=i*2.f*PI/sides,beta=(i+1)*2.f*PI/sides;
        V p0{cx+std::cos(a)*radius,y0,cz+std::sin(a)*radius,0,1,0,r,g,b,0,0};
        V p1{cx+std::cos(beta)*radius,y0,cz+std::sin(beta)*radius,0,1,0,r,g,b,0,0};
        V tip{cx,y1,cz,0,1,0,r,g,b,0,0};
        const float ux=p1.x-p0.x,uy=p1.y-p0.y,uz=p1.z-p0.z,vx=tip.x-p0.x,vy=tip.y-p0.y,vz=tip.z-p0.z;
        float nx=uy*vz-uz*vy,ny=uz*vx-ux*vz,nz=ux*vy-uy*vx;float q=std::max(.0001f,std::sqrt(nx*nx+ny*ny+nz*nz));
        p0.nx=p1.nx=tip.nx=nx/q;p0.ny=p1.ny=tip.ny=ny/q;p0.nz=p1.nz=tip.nz=nz/q;tri(m,p0,p1,tip);
    }
}
void createKingdomCastle(){
    pw::releaseModel(worldModels[M_CASTLE]);std::vector<V> mesh;
    const float sr=.60f,sg=.56f,sb=.47f;
    addCastleBox(mesh,-12.f,-.15f,-10.f,12.f,.55f,10.f,.48f,.43f,.34f);
    addCastleBox(mesh,-11.2f,.55f,-9.f,-9.9f,5.4f,9.f,sr,sg,sb);addCastleBox(mesh,9.9f,.55f,-9.f,11.2f,5.4f,9.f,sr,sg,sb);
    addCastleBox(mesh,-11.2f,.55f,7.8f,11.2f,5.4f,9.f,sr,sg,sb);addCastleBox(mesh,-9.9f,.55f,-10.f,-3.f,5.4f,-8.8f,sr,sg,sb);
    addCastleBox(mesh,3.f,.55f,-10.f,9.9f,5.4f,-8.8f,sr,sg,sb);addCastleBox(mesh,-3.f,4.3f,-10.f,3.f,5.7f,-8.7f,.66f,.61f,.51f);
    addCastleBox(mesh,-2.65f,.55f,-9.05f,2.65f,4.25f,-8.82f,.30f,.18f,.12f);
    addCastleBox(mesh,-4.1f,.55f,-3.6f,4.1f,9.2f,4.2f,.66f,.61f,.52f);addCastleBox(mesh,-4.5f,8.9f,-4.f,4.5f,9.5f,4.6f,.49f,.45f,.38f);
    for(int x=-3;x<=3;x+=2){addCastleBox(mesh,x-.42f,9.5f,-4.f,x+.42f,10.35f,-3.2f,.67f,.62f,.52f);addCastleBox(mesh,x-.42f,9.5f,3.8f,x+.42f,10.35f,4.6f,.67f,.62f,.52f);}
    const float tx[4]={-10.5f,10.5f,-10.5f,10.5f},tz[4]={-8.5f,-8.5f,8.5f,8.5f};
    for(int i=0;i<4;i++){
        addCastleCylinder(mesh,tx[i],tz[i],2.15f,.45f,7.4f,12,.64f,.60f,.51f);addCastleCylinder(mesh,tx[i],tz[i],2.35f,7.f,7.6f,12,.43f,.39f,.33f);
        addCastleCone(mesh,tx[i],tz[i],2.1f,7.55f,11.f,12,.48f,.22f,.14f);addCastleCylinder(mesh,tx[i],tz[i],.09f,10.9f,13.f,6,.72f,.64f,.43f);
        V f0{tx[i],12.7f,tz[i],0,0,1,.70f,.16f,.13f,0,0},f1{tx[i]+1.7f,12.3f,tz[i],0,0,1,.78f,.22f,.16f,0,0},f2{tx[i],11.35f,tz[i],0,0,1,.60f,.12f,.10f,0,0};tri(mesh,f0,f1,f2);
    }
    for(int x=-8;x<=8;x+=3)addCastleBox(mesh,x-.45f,5.35f,8.f,x+.45f,6.25f,8.9f,.69f,.64f,.54f);
    for(int z=-6;z<=6;z+=3){addCastleBox(mesh,-11.1f,5.35f,z-.45f,-10.2f,6.25f,z+.45f,.69f,.64f,.54f);addCastleBox(mesh,10.2f,5.35f,z-.45f,11.1f,6.25f,z+.45f,.69f,.64f,.54f);}
    addCastleCylinder(mesh,-3.4f,-8.f,.08f,.55f,7.f,6,.27f,.24f,.19f);addCastleBox(mesh,-3.35f,5.8f,-8.05f,-1.9f,5.15f,-7.98f,.72f,.16f,.12f);
    addCastleCylinder(mesh,3.4f,-8.f,.08f,.55f,7.f,6,.27f,.24f,.19f);addCastleBox(mesh,1.9f,5.8f,-8.05f,3.35f,5.15f,-7.98f,.72f,.16f,.12f);
    addCastleBox(mesh,-3.6f,2.f,-8.25f,-3.25f,3.1f,-7.9f,.92f,.55f,.19f);addCastleBox(mesh,3.25f,2.f,-8.25f,3.6f,3.1f,-7.9f,.92f,.55f,.19f);
    pw::ModelPart part{};part.count=(GLsizei)mesh.size();glGenBuffers(1,&part.buffer);glBindBuffer(GL_ARRAY_BUFFER,part.buffer);
    glBufferData(GL_ARRAY_BUFFER,mesh.size()*sizeof(V),mesh.data(),GL_STATIC_DRAW);worldModels[M_CASTLE].parts.push_back(part);worldModels[M_CASTLE].loaded=true;
}
bool inRiver(float x,float z){return std::fabs(x-riverCenter(z))<1.65f;}
bool blockedByWorld(float x,float z){
    const int cx=(int)std::floor(x/CHUNK_SIZE),cz=(int)std::floor(z/CHUNK_SIZE);
    // Deterministic tree checks remain valid while a neighbouring chunk streams in.
    for(int gz0=cz-1;gz0<=cz+1;gz0++)for(int gx0=cx-1;gx0<=cx+1;gx0++){
        for(int gz=0;gz<4;gz++)for(int gx=0;gx<4;gx++){
            const int wx=gx0*4+gx,wz=gz0*4+gz;const uint32_t h=hash2(wx,wz);
            if(h%100<39)continue;
            const float tx=gx0*CHUNK_SIZE+4.f+gx*7.7f+((h&255)/255.f-.5f)*2.2f;
            const float tz=gz0*CHUNK_SIZE+4.f+gz*7.7f+(((h>>8)&255)/255.f-.5f)*2.2f;
            const float dx=x-tx,dz=z-tz;
            if(dx*dx+dz*dz<.68f*.68f)return true;
        }
    }
    // Rocks and buildings use the same small circular collision response.
    for(const auto&c:chunks)for(const auto&p:c.props){
        if(p.radius<=0.f)continue;
        const float dx=x-p.x,dz=z-p.z,r=p.radius+.42f;
        if(dx*dx+dz*dz<r*r)return true;
    }
    return false;
}
void addProp(Chunk&c,int model,float x,float z,float rotation,float scale,float yOffset,float radius){
    if(model>=0&&model<M_COUNT&&worldModels[model].loaded)
        c.props.push_back({model,x,z,rotation,scale,yOffset,radius});
}
void buildGrass(Chunk&c){
    std::vector<V> blades;
    blades.reserve(190*3*3);
    const float x0=c.x*CHUNK_SIZE,z0=c.z*CHUNK_SIZE;
    for(int i=0;i<190;i++){
      const uint32_t h=hash2(c.x*211+i*17,c.z*197-i*23);
      const float x=x0+((h&65535u)/65535.f)*CHUNK_SIZE;
      const float z=z0+(((h>>16)&65535u)/65535.f)*CHUNK_SIZE;
      const float y=terrainHeight(x,z);
      float nx,ny,nz;normalAt(x,z,nx,ny,nz);
      if(ny<.78f||y>8.f||x*x+z*z>57.f*57.f)continue;
      const float height=.22f+((h>>8)&255u)/255.f*.34f;
      const float width=.035f+((h>>20)&31u)/900.f;
      const float angle=((h>>4)&1023u)/1023.f*6.2831853f;
      const float tone=((h>>12)&255u)/255.f;
      const float r=.12f+tone*.035f,g=.30f+tone*.20f,b=.055f+tone*.025f;
      for(int blade=0;blade<3;blade++){
        const float a=angle+blade*2.0943951f;
        const float wx=std::cos(a)*width,wz=std::sin(a)*width;
        V left{x-wx,y,z-wz,0,1,0,r,g,b,0,0};
        V right{x+wx,y,z+wz,0,1,0,r,g,b,1,0};
        V tip{x+std::cos(a+.22f)*height*.23f,y+height,z+std::sin(a+.22f)*height*.23f,
              0,1,0,r+.025f,g+.06f,b,0,1};
        tri(blades,left,right,tip);
      }
    }
    upload(blades,c.grass,c.grassCount);
}
void buildChunk(Chunk&c,int detail){
    const float x0=c.x*CHUNK_SIZE,z0=c.z*CHUNK_SIZE,step=CHUNK_SIZE/detail;
    std::vector<V> ground;ground.reserve(detail*detail*6);
    for(int iz=0;iz<detail;iz++)for(int ix=0;ix<detail;ix++){
      const float ax=x0+ix*step,bx=ax+step,az=z0+iz*step,bz=az+step;
      auto sample=[](float x,float z){
        const float h=terrainHeight(x,z);
        const float noise=(float)(hash2((int)std::floor(x*3.f),(int)std::floor(z*3.f))&255u)/255.f;
        float r,g,b;
        if(h>17.f){r=.53f+noise*.08f;g=.55f+noise*.08f;b=.53f+noise*.07f;}
        else if(h>9.f){r=.38f+noise*.06f;g=.41f+noise*.06f;b=.36f+noise*.05f;}
        else if(h>4.f){r=.31f+noise*.045f;g=.43f+noise*.055f;b=.25f+noise*.035f;}
        else{r=.20f+noise*.035f;g=.39f+noise*.065f;b=.13f+noise*.025f;}
        return point(x,h,z,r,g,b);
      };
      V a=sample(ax,az),b=sample(bx,az),d=sample(bx,bz),e=sample(ax,bz);
      tri(ground,a,e,b);tri(ground,b,e,d);
    }
    upload(ground,c.ground,c.groundCount);
    buildGrass(c);

    // Natural forest only: imported trees, bushes and weathered rock forms.
    for(int gz=0;gz<4;gz++)for(int gx=0;gx<4;gx++){
      const int wx=c.x*4+gx,wz=c.z*4+gz;const uint32_t h=hash2(wx,wz);
      if(h%100<30)continue;
      const float x=x0+4.f+gx*7.7f+((h&255u)/255.f-.5f)*2.2f;
      const float z=z0+4.f+gz*7.7f+(((h>>8)&255u)/255.f-.5f)*2.2f;
      const float y=terrainHeight(x,z);
      float nx,ny,nz;normalAt(x,z,nx,ny,nz);
      if(ny<.72f||y>13.f||x*x+z*z>63.f*63.f)continue;
      const int tree=(h>>24)%3;
      const float scale=.62f+((h>>16)&255u)/255.f*.28f;
      addProp(c,tree==0?M_PINE:(tree==1?M_PINE_TALL:M_BROADLEAF),x,z,
              ((h&1023u)/1023.f)*6.28f,scale,0.f,.58f*scale);
    }
    for(int k=0;k<3;k++){
      const uint32_t h=hash2(c.x*31+k*7,c.z*29-k*11);
      const float x=x0+5.f+((h&65535u)/65535.f)*22.f;
      const float z=z0+5.f+(((h>>8)&65535u)/65535.f)*22.f;
      const float y=terrainHeight(x,z);
      if(y<7.f&&x*x+z*z<65.f*65.f){
        const bool large=(h&1u)!=0;
        addProp(c,large?M_ROCK_LARGE:M_ROCK,x,z,(h%628u)/100.f,
                large?.72f:.82f,large?.55f:.23f,large?1.05f:.62f);
      }
    }
    for(int k=0;k<3;k++){
      const uint32_t h=hash2(c.x*17+k*13,c.z*23+k*5);
      const float x=x0+3.f+((h&65535u)/65535.f)*25.f;
      const float z=z0+3.f+(((h>>8)&65535u)/65535.f)*25.f;
      if(terrainHeight(x,z)<7.f&&x*x+z*z<62.f*62.f)
        addProp(c,M_BUSH,x,z,(h%628u)/100.f,.62f,.06f,.5f);
    }
}
void releaseChunk(Chunk&c){
    if(c.ground)glDeleteBuffers(1,&c.ground);
    if(c.water)glDeleteBuffers(1,&c.water);
    if(c.grass)glDeleteBuffers(1,&c.grass);
    c.ground=c.water=c.grass=0;c.props.clear();
}
void ensureChunks(){
    const int cx=(int)std::floor(playerX/CHUNK_SIZE),cz=(int)std::floor(playerZ/CHUNK_SIZE);
    for(size_t i=0;i<chunks.size();){
        if(std::abs(chunks[i].x-cx)>1||std::abs(chunks[i].z-cz)>1){
            releaseChunk(chunks[i]);chunks.erase(chunks.begin()+i);
        }else ++i;
    }
    static const int offsets[9][2]={{0,0},{0,-1},{1,0},{0,1},{-1,0},{1,-1},{1,1},{-1,1},{-1,-1}};
    for(const auto&offset:offsets){
        const int x=cx+offset[0],z=cz+offset[1];bool found=false;
        for(const auto&chunk:chunks)if(chunk.x==x&&chunk.z==z){found=true;break;}
        if(!found){
            Chunk chunk{};chunk.x=x;chunk.z=z;
            buildChunk(chunk,(offset[0]==0&&offset[1]==0)
                ?(highQuality?42:34):(highQuality?26:20));
            chunks.push_back(std::move(chunk));
            LOGI("Loaded world chunk %d,%d active=%d",x,z,(int)chunks.size());
            break;
        }
    }
}
void bindMesh(GLuint b){
    glBindBuffer(GL_ARRAY_BUFFER,b);
    glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(V),(void*)0);
    glEnableVertexAttribArray(1);glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(V),(void*)(3*sizeof(float)));
    glEnableVertexAttribArray(2);glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,sizeof(V),(void*)(6*sizeof(float)));
    glEnableVertexAttribArray(3);glVertexAttribPointer(3,2,GL_FLOAT,GL_FALSE,sizeof(V),(void*)(9*sizeof(float)));
    glEnableVertexAttribArray(4);glVertexAttribIPointer(4,4,GL_UNSIGNED_SHORT,sizeof(V),(void*)offsetof(V,joints));
    glEnableVertexAttribArray(5);glVertexAttribPointer(5,4,GL_FLOAT,GL_FALSE,sizeof(V),(void*)offsetof(V,weights));
}
void multiply(float*out,const float*a,const float*b){
    for(int c=0;c<4;c++)for(int r=0;r<4;r++)
        out[c*4+r]=a[r]*b[c*4]+a[4+r]*b[c*4+1]+a[8+r]*b[c*4+2]+a[12+r]*b[c*4+3];
}
void perspective(float*m,float fovy,float aspect,float n,float f){
    for(int i=0;i<16;i++)m[i]=0;const float q=1.f/std::tan(fovy*.5f);
    m[0]=q/aspect;m[5]=q;m[10]=(f+n)/(n-f);m[11]=-1;m[14]=(2*f*n)/(n-f);
}
void lookAt(float*m,float ex,float ey,float ez,float cx,float cy,float cz){
    float fx=cx-ex,fy=cy-ey,fz=cz-ez,l=std::sqrt(fx*fx+fy*fy+fz*fz);fx/=l;fy/=l;fz/=l;
    float sx=-fz,sy=0,sz=fx;l=std::sqrt(sx*sx+sy*sy+sz*sz);sx/=l;sy/=l;sz/=l;
    float ux=sy*fz-sz*fy,uy=sz*fx-sx*fz,uz=sx*fy-sy*fx;
    m[0]=sx;m[1]=ux;m[2]=-fx;m[3]=0;m[4]=sy;m[5]=uy;m[6]=-fy;m[7]=0;
    m[8]=sz;m[9]=uz;m[10]=-fz;m[11]=0;
    m[12]=-(sx*ex+sy*ey+sz*ez);m[13]=-(ux*ex+uy*ey+uz*ez);m[14]=fx*ex+fy*ey+fz*ez;m[15]=1;
}
void makeModelMatrix(float*m,float x,float y,float z,float rot,float scale){
    const float c=std::cos(rot)*scale,s=std::sin(rot)*scale;
    const float v[16]={c,0,-s,0,0,scale,0,0,s,0,c,0,x,y,z,1};std::copy(v,v+16,m);
}
void makeCharacterModelMatrix(float*m,float x,float y,float z,float yawAngle,float rollAngle,float scale){
    const float c=std::cos(yawAngle),s=std::sin(yawAngle),cr=std::cos(rollAngle),sr=std::sin(rollAngle),pivot=.82f*scale;
    const float v[16]={c*scale,0,-s*scale,0,s*sr*scale,cr*scale,c*sr*scale,0,s*cr*scale,-sr*scale,c*cr*scale,0,x-s*sr*pivot,y+pivot-cr*pivot,z-c*sr*pivot,1};std::copy(v,v+16,m);
}
void applyBoneDelta(pw::CharacterAsset&character,const char*name,float ax,float ay,float az,float angle){
    const float length=std::max(.0001f,std::sqrt(ax*ax+ay*ay+az*az));ax/=length;ay/=length;az/=length;
    const float half=angle*.5f,sn=std::sin(half),qx=ax*sn,qy=ay*sn,qz=az*sn,qw=std::cos(half);
    for(auto&node:character.nodes)if(node.name==name){
        const float x=node.rotation[0],y=node.rotation[1],z=node.rotation[2],w=node.rotation[3];
        node.rotation[0]=w*qx+x*qw+y*qz-z*qy;node.rotation[1]=w*qy-x*qz+y*qw+z*qx;
        node.rotation[2]=w*qz+x*qy-y*qx+z*qw;node.rotation[3]=w*qw-x*qx-y*qy-z*qz;break;
    }
}
void applyProceduralActionPose(pw::CharacterAsset&character,int action,float time,float duration){
    const float p=std::clamp(time/std::max(.01f,duration),0.f,1.f),envelope=std::sin(p*PI);
    if(action==ACTION_JUMP){
        applyBoneDelta(character,"upperleg.l",1,0,0,.48f*envelope);applyBoneDelta(character,"upperleg.r",1,0,0,.48f*envelope);
        applyBoneDelta(character,"upperarm.l",1,0,0,-.62f*envelope);applyBoneDelta(character,"upperarm.r",1,0,0,-.62f*envelope);
        applyBoneDelta(character,"spine",1,0,0,-.13f*envelope);
    }else if(action==ACTION_ROLL){
        const float tuck=std::sin(std::min(1.f,p*2.2f)*PI*.5f);
        applyBoneDelta(character,"upperarm.l",0,0,1,-.72f*tuck);applyBoneDelta(character,"upperarm.r",0,0,1,.72f*tuck);
        applyBoneDelta(character,"upperleg.l",1,0,0,.58f*tuck);applyBoneDelta(character,"upperleg.r",1,0,0,.58f*tuck);
        applyBoneDelta(character,"spine",1,0,0,.20f*tuck);
    }
}
void capturePoseBlend(){
    if(!playerCharacter.loaded||playerCharacter.nodes.empty()){poseBlendActive=false;return;}
    const size_t count=playerCharacter.nodes.size();
    poseBlendTranslation.resize(count*3);poseBlendRotation.resize(count*4);poseBlendScale.resize(count*3);
    for(size_t i=0;i<count;i++){
        const auto&node=playerCharacter.nodes[i];
        std::copy(node.translation,node.translation+3,poseBlendTranslation.begin()+i*3);
        std::copy(node.rotation,node.rotation+4,poseBlendRotation.begin()+i*4);
        std::copy(node.scale,node.scale+3,poseBlendScale.begin()+i*3);
    }
    poseBlendElapsed=0.f;poseBlendActive=true;
}
void blendPoseFromPrevious(float dt){
    if(!poseBlendActive||!playerCharacter.loaded)return;
    poseBlendElapsed+=std::clamp(dt,0.f,.05f);
    constexpr float duration=.20f;
    const float t=std::clamp(poseBlendElapsed/duration,0.f,1.f),blend=t*t*(3.f-2.f*t);
    for(size_t i=0;i<playerCharacter.nodes.size();i++){
        auto&node=playerCharacter.nodes[i];
        for(int k=0;k<3;k++){
            node.translation[k]=poseBlendTranslation[i*3+(size_t)k]+(node.translation[k]-poseBlendTranslation[i*3+(size_t)k])*blend;
            node.scale[k]=poseBlendScale[i*3+(size_t)k]+(node.scale[k]-poseBlendScale[i*3+(size_t)k])*blend;
        }
        float from[4],to[4];for(int k=0;k<4;k++){from[k]=poseBlendRotation[i*4+(size_t)k];to[k]=node.rotation[k];}
        float dot=from[0]*to[0]+from[1]*to[1]+from[2]*to[2]+from[3]*to[3];
        if(dot<0.f){dot=-dot;for(float&v:to)v=-v;}
        if(dot>.9995f){
            float norm=0.f;for(int k=0;k<4;k++){node.rotation[k]=from[k]+(to[k]-from[k])*blend;norm+=node.rotation[k]*node.rotation[k];}
            norm=1.f/std::max(.0001f,std::sqrt(norm));for(float&v:node.rotation)v*=norm;
        }else{
            const float theta=std::acos(std::clamp(dot,-1.f,1.f)),sinTheta=std::max(.0001f,std::sin(theta));
            const float a=std::sin((1.f-blend)*theta)/sinTheta,b=std::sin(blend*theta)/sinTheta;
            for(int k=0;k<4;k++)node.rotation[k]=from[k]*a+to[k]*b;
        }
    }
    pw::rebuildCharacterPose(playerCharacter);if(t>=1.f)poseBlendActive=false;
}
void drawAsset(const Prop&p,const float*vp,float eyeX,float eyeY,float eyeZ){
    if(p.model<0||p.model>=M_COUNT)return;
    const float dx=p.x-eyeX,dy=terrainHeight(p.x,p.z)-eyeY,dz=p.z-eyeZ;
    const float drawRadius=highQuality?82.f:72.f;
    if(dx*dx+dy*dy+dz*dz>drawRadius*drawRadius)return;
    float model[16],mvp[16];
    makeModelMatrix(model,p.x,terrainHeight(p.x,p.z)+p.yOffset,p.z,p.rotation,p.scale);
    multiply(mvp,vp,model);
    glUniformMatrix4fv(mvpLoc,1,GL_FALSE,mvp);glUniformMatrix4fv(modelLoc,1,GL_FALSE,model);
    glUniform1i(waterLoc,0);
    for(const auto&part:worldModels[p.model].parts){
        glUniform1i(useTextureLoc,part.texture?1:0);
        if(part.texture){glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,part.texture);}
        bindMesh(part.buffer);glDrawArrays(GL_TRIANGLES,0,part.count);
    }
}
void movePlayer(float dx,float dz){
    const float distance=std::sqrt(dx*dx+dz*dz);
    const int steps=std::max(1,(int)std::ceil(distance/.16f));
    const float sx=dx/(float)steps,sz=dz/(float)steps;
    for(int i=0;i<steps;i++){
        float nx=std::clamp(playerX+sx,-100000.f,100000.f);
        float nz=std::clamp(playerZ+sz,-100000.f,100000.f);
        const float radius=std::sqrt(nx*nx+nz*nz);
        if(radius>65.f){nx*=65.f/radius;nz*=65.f/radius;}
        if(!blockedByWorld(nx,nz)){playerX=nx;playerZ=nz;}
        else{
            if(!blockedByWorld(nx,playerZ))playerX=nx;else velocityX=0.f;
            if(!blockedByWorld(playerX,nz))playerZ=nz;else velocityZ=0.f;
            break;
        }
    }
}
void simulate(float dt){
    dt=std::clamp(dt,0.f,.05f);
    float rawStickX=0.f,rawStickY=0.f;
    bool sprintNow=false;
    {
        std::lock_guard<std::mutex> lock(inputMutex);
        rawStickX=moveStickX;rawStickY=moveStickY;sprintNow=sprintRequested;
    }
    float stickX=std::clamp(rawStickX,-1.f,1.f);
    float stickForward=std::clamp(-rawStickY,-1.f,1.f);
    float rawLength=std::sqrt(stickX*stickX+stickForward*stickForward);
    sprintActiveFrame=sprintNow;
    constexpr float deadZone=.10f;
    float inputLength=rawLength>deadZone?std::clamp((rawLength-deadZone)/(1.f-deadZone),0.f,1.f):0.f;
    inputLength=inputLength*inputLength*(3.f-2.f*inputLength);
    if(rawLength>1e-4f){stickX=stickX/rawLength*inputLength;stickForward=stickForward/rawLength*inputLength;}
    else{stickX=0.f;stickForward=0.f;}
    const bool hasInput=inputLength>.025f;
    const bool inWater=inRiver(playerX,playerZ);
    const float blockSpeedScale=playerAction==ACTION_BLOCK?.42f:1.f;
    const float topSpeed=(sprintNow?5.15f:3.45f)*(inWater?.68f:1.f)*blockSpeedScale;
    float targetX=(std::sin(yaw)*stickForward+std::cos(yaw)*stickX)*topSpeed*inputLength;
    float targetZ=(-std::cos(yaw)*stickForward+std::sin(yaw)*stickX)*topSpeed*inputLength;
    if(playerAction==ACTION_ROLL){
        const float progress=std::clamp(playerActionTime/.68f,0.f,1.f);
        const float rollSpeed=5.0f*(progress<.55f?1.f:(1.f-progress)/.45f);
        targetX=std::sin(rollFacingYaw)*rollSpeed;targetZ=-std::cos(rollFacingYaw)*rollSpeed;
    }
    const float velocityDot=targetX*velocityX+targetZ*velocityZ;
    const bool reversing=hasInput&&velocityDot<-.15f;
    const float acceleration=hasInput?(inWater?(reversing?13.f:9.f):(reversing?26.f:19.f))
                                      :(inWater?10.f:22.f);
    const float maxDelta=acceleration*dt;
    velocityX+=std::clamp(targetX-velocityX,-maxDelta,maxDelta);
    velocityZ+=std::clamp(targetZ-velocityZ,-maxDelta,maxDelta);

    movePlayer(velocityX*dt,velocityZ*dt);
    const float speed=std::sqrt(velocityX*velocityX+velocityZ*velocityZ);
    if(!hasInput&&speed<.055f){velocityX=0.f;velocityZ=0.f;}
    if(playerAction!=ACTION_ROLL&&inputLength>.06f){
        const float desired=std::atan2(targetX,-targetZ);
        const float angleDelta=std::atan2(std::sin(desired-playerFacingYaw),std::cos(desired-playerFacingYaw));
        playerFacingYaw+=angleDelta*std::min(1.f,dt*18.f);
    }else if(playerAction!=ACTION_ROLL&&speed>.18f){
        const float desired=std::atan2(velocityX,-velocityZ);
        const float angleDelta=std::atan2(std::sin(desired-playerFacingYaw),std::cos(desired-playerFacingYaw));
        playerFacingYaw+=angleDelta*std::min(1.f,dt*15.f);
    }
    if(jumpY>0.f||jumpVelocity>0.f){
        jumpY+=jumpVelocity*dt;jumpVelocity-=13.5f*dt;
        if(jumpY<=0.f){jumpY=0.f;jumpVelocity=0.f;}
    }
    if(playerAction!=ACTION_NONE){
        playerActionTime+=dt;
        const bool finished=(playerAction==ACTION_JUMP&&playerActionTime>.18f&&jumpY<=0.f&&jumpVelocity<=0.f)
            ||(playerAction!=ACTION_JUMP&&playerAction!=ACTION_BLOCK&&playerActionTime>=playerActionDuration);
        if(finished){playerAction=ACTION_NONE;playerActionTime=0.f;playerActionDuration=0.f;activeAttackClip=-1;}
    }
    const float animationRate=speed>3.45f
        ?std::clamp(.82f+(speed/5.15f)*.38f,.82f,1.25f)
        :(speed>.16f?std::clamp(.58f+(speed/3.45f)*.48f,.58f,1.08f):.72f);
    animationTime+=dt*(2.f+speed*2.2f);characterTime+=dt*animationRate;worldTime+=dt;
}
}

extern "C" JNIEXPORT void JNICALL Java_com_pocketworld3d_MainActivity_nativeInit(JNIEnv*env,jclass,jobject javaAssets){
    for(auto&c:chunks)releaseChunk(c);chunks.clear();
    if(program)glDeleteProgram(program);program=0;
    if(playerBuffer)glDeleteBuffers(1,&playerBuffer);playerBuffer=0;
    if(groundTexture)glDeleteTextures(1,&groundTexture);groundTexture=0;
    if(skyProgram)glDeleteProgram(skyProgram);skyProgram=0;
    if(oceanBuffer)glDeleteBuffers(1,&oceanBuffer);oceanBuffer=0;oceanCount=0;
    {
        std::lock_guard<std::mutex> lock(inputMutex);
        moveStickX=moveStickY=lookPendingX=lookPendingY=0.f;
        sprintRequested=false;qualityRequestPending=false;blockHeld=false;
        jumpRequestPending=false;resetRequestPending=false;attackRequestPending=false;rollRequestPending=false;
    }
    velocityX=velocityZ=jumpY=jumpVelocity=0.f;
    playerAction=ACTION_NONE;playerActionTime=playerActionDuration=0.f;activeAttackClip=-1;attackVariant=0;
    playerX=playerZ=yaw=yawTarget=playerFacingYaw=0.f;
    cameraPitch=cameraPitchTarget=.30f;poseBlendActive=false;poseBlendElapsed=0.f;previousPoseAction=-1;
    characterTime=0.f;previousLocomotionClip=-1;
    assetManager=AAssetManager_fromJava(env,javaAssets);
    const char*version=(const char*)glGetString(GL_VERSION);LOGI("OpenGL device: %s",version?version:"unknown");
    if(!makeProgram()){LOGE("Could not initialize GLES renderer");return;}
    skyProgram=makeSkyProgram();
    for(auto&model:worldModels)pw::releaseModel(model);
    pw::releaseCharacter(playerCharacter);
    loadWorldModels();
    if(!simpleRenderer){
        const bool characterLoaded=pw::loadCharacter(assetManager,"models/casual_man.glb",playerCharacter);
        if(!characterLoaded)LOGE("Rigged human asset could not be loaded; hiding player instead of drawing a placeholder.");
    }else{
        LOGE("Skeletal renderer unavailable; hiding player instead of drawing a placeholder.");
    }
    buildOcean();
    if(boneBuffer)glDeleteBuffers(1,&boneBuffer);
    glGenBuffers(1,&boneBuffer);
    glBindBuffer(GL_UNIFORM_BUFFER,boneBuffer);
    glBufferData(GL_UNIFORM_BUFFER,sizeof(float)*64*16,nullptr,GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER,0,boneBuffer);
    makeGroundTexture();
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDisable(GL_CULL_FACE);
    glClearColor(.25f,.48f,.68f,1.f);
    worldTime=0.f;
    ensureChunks();
}
extern "C" JNIEXPORT void JNICALL Java_com_pocketworld3d_MainActivity_nativeResize(JNIEnv*,jclass,jint w,jint h){
    viewW=std::max(1,(int)w);viewH=std::max(1,(int)h);glViewport(0,0,viewW,viewH);
}
extern "C" JNIEXPORT void JNICALL Java_com_pocketworld3d_MainActivity_nativeTouch(JNIEnv*,jclass,jfloat dx,jfloat dy,jint action){
    std::lock_guard<std::mutex> lock(inputMutex);
    if(action==2){
        lookPendingX=std::clamp(lookPendingX+dx,-2.f,2.f);
        lookPendingY=std::clamp(lookPendingY+dy,-2.f,2.f);
    }else if(action==3){
        jumpRequestPending=true;
    }else if(action==10){
        attackRequestPending=true;
    }else if(action==11){
        rollRequestPending=true;
    }else if(action==12){
        blockHeld=true;
    }else if(action==13){
        blockHeld=false;
    }else if(action==4){
        moveStickX=std::clamp(dx,-1.f,1.f);
        moveStickY=std::clamp(dy,-1.f,1.f);
    }else if(action==5){
        moveStickX=0.f;moveStickY=0.f;
    }else if(action==6){
        sprintRequested=true;
    }else if(action==7){
        sprintRequested=false;
    }else if(action==8){
        qualityRequested=dx>.5f;
        qualityRequestPending=true;
    }else if(action==9){
        resetRequestPending=true;
        moveStickX=moveStickY=0.f;
        sprintRequested=false;
        blockHeld=false;
    }
}
extern "C" JNIEXPORT void JNICALL Java_com_pocketworld3d_MainActivity_nativeRender(JNIEnv*,jclass,jfloat deltaSeconds){
    if(!program){glClearColor(.49f,.67f,.76f,1.f);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);return;}
    float lookX=0.f,lookY=0.f;
    bool doJump=false,doAttack=false,doRoll=false,doReset=false,doQuality=false,requestedQuality=false,blockNow=false;
    {
        std::lock_guard<std::mutex> lock(inputMutex);
        lookX=lookPendingX;lookY=lookPendingY;lookPendingX=lookPendingY=0.f;
        doJump=jumpRequestPending;jumpRequestPending=false;
        doAttack=attackRequestPending;attackRequestPending=false;doRoll=rollRequestPending;rollRequestPending=false;
        doReset=resetRequestPending;resetRequestPending=false;
        doQuality=qualityRequestPending;qualityRequestPending=false;
        requestedQuality=qualityRequested;blockNow=blockHeld;
    }
        const float frameDt=std::clamp(deltaSeconds,0.f,.05f);
    yawTarget=std::atan2(std::sin(yawTarget-lookX*4.0f),std::cos(yawTarget-lookX*4.0f));
    cameraPitchTarget=std::clamp(cameraPitchTarget+lookY*1.35f,-.12f,.80f);
    const float cameraBlend=1.f-std::exp(-14.f*frameDt);
    const float yawDelta=std::atan2(std::sin(yawTarget-yaw),std::cos(yawTarget-yaw));
    yaw+=yawDelta*cameraBlend;
    cameraPitch+=(cameraPitchTarget-cameraPitch)*(1.f-std::exp(-11.f*frameDt));
    if(std::sqrt(velocityX*velocityX+velocityZ*velocityZ)<.18f)
        playerFacingYaw=yaw;
    if(doReset){
        playerX=0.f;playerZ=0.f;yaw=yawTarget=0.f;playerFacingYaw=0.f;
        velocityX=velocityZ=0.f;jumpY=jumpVelocity=0.f;
    }
    if(blockNow&&playerCharacter.blockClip>=0&&playerAction!=ACTION_ROLL&&playerAction!=ACTION_JUMP&&playerAction!=ACTION_ATTACK){
        if(playerAction!=ACTION_BLOCK){playerAction=ACTION_BLOCK;playerActionTime=0.f;
            playerActionDuration=playerCharacter.clips[(size_t)playerCharacter.blockClip].duration;activeAttackClip=-1;}
    }else if(!blockNow&&playerAction==ACTION_BLOCK){
        playerAction=ACTION_NONE;playerActionTime=0.f;playerActionDuration=0.f;
    }
    if(doJump&&jumpY<=0.f&&jumpVelocity<=0.f&&playerAction!=ACTION_ROLL){
        jumpVelocity=5.3f;playerAction=ACTION_JUMP;playerActionTime=0.f;playerActionDuration=.82f;activeAttackClip=-1;
    }
    if(doAttack&&jumpY<=.02f&&playerAction!=ACTION_ROLL){
        const int selected=(attackVariant++%2==0)?playerCharacter.attackChopClip:playerCharacter.attackSliceClip;
        if(selected>=0){playerAction=ACTION_ATTACK;activeAttackClip=selected;playerActionTime=0.f;
            playerActionDuration=std::max(.45f,playerCharacter.clips[(size_t)selected].duration);}
    }
    if(doRoll&&jumpY<=.02f){playerAction=ACTION_ROLL;playerActionTime=0.f;playerActionDuration=.68f;rollFacingYaw=playerFacingYaw;velocityX=velocityZ=0.f;activeAttackClip=-1;}
    if(doQuality&&requestedQuality!=highQuality){
        highQuality=requestedQuality;
        for(auto&chunk:chunks)releaseChunk(chunk);
        chunks.clear();
    }
    simulate(deltaSeconds);ensureChunks();glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    const float ground=terrainHeight(playerX,playerZ);
    const float bob=std::min(.045f,std::sqrt(velocityX*velocityX+velocityZ*velocityZ)*.012f)
                   *std::fabs(std::sin(animationTime*5.f));
    const float distance=7.6f;
    const float horizontalDistance=distance*std::cos(cameraPitch);
    const float targetY=ground+1.12f+jumpY;
    const float ex=playerX-std::sin(yaw)*horizontalDistance;
    const float ey=targetY+std::sin(cameraPitch)*distance;
    const float ez=playerZ+std::cos(yaw)*horizontalDistance;
    float view[16],proj[16],vp[16];lookAt(view,ex,ey,ez,playerX,targetY,playerZ);
    perspective(proj,.94f,(float)viewW/(float)viewH,.1f,160.f);multiply(vp,proj,view);
    if(skyProgram){
        glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);
        glUseProgram(skyProgram);
        if(skyTimeLoc>=0)glUniform1f(skyTimeLoc,worldTime);
        if(skyResolutionLoc>=0)glUniform2f(skyResolutionLoc,(float)viewW,(float)viewH);
        glDrawArrays(GL_TRIANGLES,0,3);
        glDepthMask(GL_TRUE);glEnable(GL_DEPTH_TEST);
    }
    glUseProgram(program);
    glUniform3f(lightLoc,-.38f,-.82f,-.31f);glUniform3f(eyeLoc,ex,ey,ez);
    glUniform1f(timeLoc,worldTime);glUniform1i(waterLoc,0);glUniform1i(skinnedLoc,0);
    glUniform1i(vegetationLoc,0);

    const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    // Ocean is a camera-following tiled surface surrounding the island.
    if(oceanBuffer&&oceanCount>0){
        float seaModel[16],seaMvp[16];
        makeModelMatrix(seaModel,playerX,-1.55f,playerZ,0.f,1.f);
        multiply(seaMvp,vp,seaModel);
        glUniformMatrix4fv(modelLoc,1,GL_FALSE,seaModel);
        glUniformMatrix4fv(mvpLoc,1,GL_FALSE,seaMvp);
        glUniform1i(useTextureLoc,0);glUniform1i(waterLoc,1);glUniform1i(skinnedLoc,0);
        bindMesh(oceanBuffer);glDrawArrays(GL_TRIANGLES,0,oceanCount);
        glUniform1i(waterLoc,0);
    }

    glUniformMatrix4fv(modelLoc,1,GL_FALSE,identity);glUniformMatrix4fv(mvpLoc,1,GL_FALSE,vp);
    glUniform1i(useTextureLoc,1);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,groundTexture);
    for(const auto&c:chunks){bindMesh(c.ground);glDrawArrays(GL_TRIANGLES,0,c.groundCount);}

    // Dense lightweight grass blades sway in the wind without physics objects.
    glUniform1i(useTextureLoc,0);glUniform1i(vegetationLoc,1);
    for(const auto&c:chunks){if(c.grass&&c.grassCount>0){bindMesh(c.grass);glDrawArrays(GL_TRIANGLES,0,c.grassCount);}}
    glUniform1i(vegetationLoc,0);

    for(const auto&c:chunks)for(const auto&p:c.props)drawAsset(p,vp,ex,ey,ez);

    float actorModel[16];
    const float playerSpeed=std::sqrt(velocityX*velocityX+velocityZ*velocityZ);
    const float rollProgress=(playerAction==ACTION_ROLL)?std::clamp(playerActionTime/std::max(.01f,playerActionDuration),0.f,1.f):0.f;
    const float rollAngle=(playerAction==ACTION_ROLL)?rollProgress*2.f*PI:0.f;
    makeCharacterModelMatrix(actorModel,playerX,ground+jumpY+bob,playerZ,playerFacingYaw+PI,rollAngle,1.0f);
    int locomotion=playerCharacter.idleClip;
    if(sprintActiveFrame&&playerSpeed>2.2f&&playerCharacter.runClip>=0)locomotion=playerCharacter.runClip;
    else if(playerSpeed>.16f&&playerCharacter.walkClip>=0)locomotion=playerCharacter.walkClip;
    const int selectedClip=(playerAction==ACTION_ATTACK&&activeAttackClip>=0)?activeAttackClip:
        (playerAction==ACTION_BLOCK&&playerCharacter.blockClip>=0)?playerCharacter.blockClip:locomotion;
    const int actionMode=(int)playerAction;
    if(selectedClip!=previousLocomotionClip||actionMode!=previousPoseAction){
        capturePoseBlend();if(selectedClip!=previousLocomotionClip)characterTime=0.f;
        previousLocomotionClip=selectedClip;previousPoseAction=actionMode;
    }
    if(playerCharacter.loaded){
        float clipTime=characterTime;
        if(playerAction==ACTION_ATTACK)clipTime=playerActionTime;
        else if(playerAction==ACTION_BLOCK&&playerCharacter.blockClip>=0){
            const float duration=playerCharacter.clips[(size_t)playerCharacter.blockClip].duration;
            clipTime=duration>0.f?std::min(playerActionTime,std::max(0.f,duration-.001f)):0.f;
        }
        pw::updateCharacter(playerCharacter,selectedClip,clipTime);
        if(playerAction==ACTION_JUMP||playerAction==ACTION_ROLL){
            applyProceduralActionPose(playerCharacter,playerAction,playerActionTime,playerActionDuration);
            pw::rebuildCharacterPose(playerCharacter);
        }
        blendPoseFromPrevious(frameDt);
        float palette[64*16];
        for(const auto&part:playerCharacter.parts){
            if(part.nodeIndex<0||part.nodeIndex>=(int)playerCharacter.nodes.size())continue;
            float partModel[16],partMvp[16];
            multiply(partModel,actorModel,playerCharacter.nodes[(size_t)part.nodeIndex].world);
            multiply(partMvp,vp,partModel);
            glUniformMatrix4fv(mvpLoc,1,GL_FALSE,partMvp);glUniformMatrix4fv(modelLoc,1,GL_FALSE,partModel);
            const bool hasSkin=part.skinIndex>=0&&part.skinIndex<(int)playerCharacter.skins.size();
            glUniform1i(skinnedLoc,hasSkin?1:0);
            if(hasSkin&&boneBuffer){
                pw::getCharacterSkinPalette(playerCharacter,part.skinIndex,part.nodeIndex,palette);
                glBindBuffer(GL_UNIFORM_BUFFER,boneBuffer);
                glBufferSubData(GL_UNIFORM_BUFFER,0,sizeof(palette),palette);
                glBindBufferBase(GL_UNIFORM_BUFFER,0,boneBuffer);
                if(bonePaletteLoc>=0)glUniformMatrix4fv(bonePaletteLoc,48,GL_FALSE,palette);
            }
            glUniform1i(useTextureLoc,part.texture?1:0);
            if(part.texture){glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,part.texture);}
            bindMesh(part.buffer);glDrawArrays(GL_TRIANGLES,0,part.count);
        }
    }
    glUniform1i(skinnedLoc,0);
    glDisableVertexAttribArray(0);glDisableVertexAttribArray(1);glDisableVertexAttribArray(2);
    glDisableVertexAttribArray(3);glDisableVertexAttribArray(4);glDisableVertexAttribArray(5);
}
