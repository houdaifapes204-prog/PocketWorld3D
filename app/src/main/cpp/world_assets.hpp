#pragma once
#include <GLES3/gl3.h>
#include <android/asset_manager.h>
#include <cstdint>
#include <string>
#include <vector>

namespace pw {
struct V {
    float x,y,z,nx,ny,nz,r,g,b,u,v;
    uint16_t joints[4]{};
    float weights[4]{};
};
struct ModelPart {
    GLuint buffer=0;
    GLuint texture=0;
    GLsizei count=0;
};
struct ModelAsset {
    std::vector<ModelPart> parts;
    bool loaded=false;
};
struct CharacterPart {
    GLuint buffer=0;
    GLuint texture=0;
    GLsizei count=0;
    int nodeIndex=-1;
    int skinIndex=-1;
};
struct CharacterNode {
    std::string name;
    int parent=-1;
    float baseTranslation[3]{0.f,0.f,0.f};
    float baseRotation[4]{0.f,0.f,0.f,1.f};
    float baseScale[3]{1.f,1.f,1.f};
    float translation[3]{0.f,0.f,0.f};
    float rotation[4]{0.f,0.f,0.f,1.f};
    float scale[3]{1.f,1.f,1.f};
    float world[16]{};
};
struct CharacterSkin {
    std::vector<int> joints;
    std::vector<float> inverseBind;
};
struct AnimationChannel {
    int nodeIndex=-1;
    int path=0; // 0 translation, 1 rotation, 2 scale
    int components=3;
    std::vector<float> times;
    std::vector<float> values;
};
struct AnimationClip {
    std::string name;
    float duration=0.f;
    std::vector<AnimationChannel> channels;
};
struct CharacterAsset {
    std::vector<CharacterPart> parts;
    std::vector<CharacterNode> nodes;
    std::vector<CharacterSkin> skins;
    std::vector<AnimationClip> clips;
    std::vector<GLuint> textures;
    bool loaded=false;
    int idleClip=-1;
    int walkClip=-1;
    int runClip=-1;
    int attackChopClip=-1;
    int attackSliceClip=-1;
    int reloadClip=-1;
    int shootClip=-1;
    int blockClip=-1;
    int cheerClip=-1;
    int deathClip=-1;
    int hitClip=-1;
};

bool loadModel(AAssetManager* manager,const char* path,ModelAsset& out);
void releaseModel(ModelAsset& model);
bool loadCharacter(AAssetManager* manager,const char* path,CharacterAsset& out);
void updateCharacter(CharacterAsset& character,int clipIndex,float timeSeconds);
void rebuildCharacterPose(CharacterAsset& character);
void getCharacterSkinPalette(const CharacterAsset& character,int skinIndex,int meshNodeIndex,float out64x16[64*16]);
void releaseCharacter(CharacterAsset& character);
}
