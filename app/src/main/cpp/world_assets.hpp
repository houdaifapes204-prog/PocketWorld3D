#pragma once
#include <GLES3/gl3.h>
#include <android/asset_manager.h>
#include <vector>

namespace pw {
struct V {
    float x,y,z,nx,ny,nz,r,g,b,u,v;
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
bool loadModel(AAssetManager* manager,const char* path,ModelAsset& out);
void releaseModel(ModelAsset& model);
}
