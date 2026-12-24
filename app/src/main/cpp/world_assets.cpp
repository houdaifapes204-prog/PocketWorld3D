#include "world_assets.hpp"

#include <android/asset_manager.h>
#include <android/log.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <unordered_map>
#include <vector>

#define CGLTF_IMPLEMENTATION
#include "third_party/cgltf.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "third_party/stb_image.h"

#define ASSET_LOG(...) __android_log_print(ANDROID_LOG_INFO,"PocketWorldAssets",__VA_ARGS__)
#define ASSET_ERR(...) __android_log_print(ANDROID_LOG_ERROR,"PocketWorldAssets",__VA_ARGS__)

namespace pw {
namespace {
bool readAsset(AAssetManager* manager,const char* path,std::vector<unsigned char>& bytes) {
    if(!manager) return false;
    AAsset* asset=AAssetManager_open(manager,path,AASSET_MODE_BUFFER);
    if(!asset) { ASSET_ERR("Asset missing: %s",path); return false; }
    const off_t length=AAsset_getLength(asset);
    if(length<=0 || length>32*1024*1024) { AAsset_close(asset); return false; }
    bytes.resize((size_t)length);
    const int got=AAsset_read(asset,bytes.data(),(size_t)length);
    AAsset_close(asset);
    return got==length;
}

GLuint makeTexture(const cgltf_image* image) {
    if(!image || !image->buffer_view) return 0;
    const uint8_t* encoded=cgltf_buffer_view_data(image->buffer_view);
    const cgltf_size encodedSize=image->buffer_view->size;
    if(!encoded || encodedSize==0 || encodedSize>8*1024*1024) return 0;
    int width=0,height=0,channels=0;
    stbi_uc* pixels=stbi_load_from_memory(encoded,(int)encodedSize,&width,&height,&channels,4);
    if(!pixels || width<=0 || height<=0) {
        if(pixels) stbi_image_free(pixels);
        return 0;
    }
    GLuint texture=0;
    glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D,texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    glPixelStorei(GL_UNPACK_ALIGNMENT,4);
    stbi_image_free(pixels);
    return texture;
}

const cgltf_accessor* findAttribute(const cgltf_primitive* primitive,cgltf_attribute_type type,int index=0) {
    for(cgltf_size i=0;i<primitive->attributes_count;i++) {
        const cgltf_attribute& a=primitive->attributes[i];
        if(a.type==type && a.index==index) return a.data;
    }
    return nullptr;
}

void appendPrimitive(const cgltf_primitive* primitive,ModelAsset& out,
                    std::unordered_map<const cgltf_image*,GLuint>& textureCache) {
    if(primitive->type!=cgltf_primitive_type_triangles) return;
    const cgltf_accessor* positions=findAttribute(primitive,cgltf_attribute_type_position);
    if(!positions || positions->count<3) return;
    const cgltf_accessor* normals=findAttribute(primitive,cgltf_attribute_type_normal);
    const cgltf_accessor* colors=findAttribute(primitive,cgltf_attribute_type_color);
    const cgltf_accessor* uvs=findAttribute(primitive,cgltf_attribute_type_texcoord);
    float factor[4]={1.f,1.f,1.f,1.f};
    const cgltf_image* image=nullptr;
    if(primitive->material && primitive->material->has_pbr_metallic_roughness) {
        const auto& pbr=primitive->material->pbr_metallic_roughness;
        for(int k=0;k<4;k++) factor[k]=pbr.base_color_factor[k];
        if(pbr.base_color_texture.texture) image=pbr.base_color_texture.texture->image;
    }
    GLuint texture=0;
    if(image) {
        auto it=textureCache.find(image);
        if(it!=textureCache.end()) texture=it->second;
        else { texture=makeTexture(image); textureCache.emplace(image,texture); }
    }

    const cgltf_size sourceCount=primitive->indices?primitive->indices->count:positions->count;
    const cgltf_size triangleCount=sourceCount/3;
    if(triangleCount==0 || triangleCount>250000) return;
    std::vector<V> vertices;
    vertices.reserve((size_t)triangleCount*3);
    for(cgltf_size tri=0;tri<triangleCount;tri++) {
        V triVerts[3]{};
        bool valid=true;
        for(int corner=0;corner<3;corner++) {
            const cgltf_size streamIndex=tri*3+(cgltf_size)corner;
            const cgltf_size vertexIndex=primitive->indices
                ? cgltf_accessor_read_index(primitive->indices,streamIndex) : streamIndex;
            float p[4]={0,0,0,1},n[4]={0,1,0,0},col[4]={1,1,1,1},uv[4]={0,0,0,0};
            if(!cgltf_accessor_read_float(positions,vertexIndex,p,3)) { valid=false; break; }
            if(normals) cgltf_accessor_read_float(normals,vertexIndex,n,3);
            if(colors) cgltf_accessor_read_float(colors,vertexIndex,col,4);
            if(uvs) cgltf_accessor_read_float(uvs,vertexIndex,uv,2);
            triVerts[corner]={p[0],p[1],p[2],n[0],n[1],n[2],
                col[0]*factor[0],col[1]*factor[1],col[2]*factor[2],uv[0],uv[1]};
        }
        if(!valid) continue;
        if(!normals) {
            const float ux=triVerts[1].x-triVerts[0].x,uy=triVerts[1].y-triVerts[0].y,uz=triVerts[1].z-triVerts[0].z;
            const float vx=triVerts[2].x-triVerts[0].x,vy=triVerts[2].y-triVerts[0].y,vz=triVerts[2].z-triVerts[0].z;
            float nx=uy*vz-uz*vy,ny=uz*vx-ux*vz,nz=ux*vy-uy*vx;
            const float len=std::max(.0001f,std::sqrt(nx*nx+ny*ny+nz*nz));
            for(auto& v:triVerts){v.nx=nx/len;v.ny=ny/len;v.nz=nz/len;}
        }
        vertices.insert(vertices.end(),triVerts,triVerts+3);
    }
    if(vertices.empty()) return;
    ModelPart part{};
    part.count=(GLsizei)vertices.size();
    part.texture=texture;
    glGenBuffers(1,&part.buffer);
    glBindBuffer(GL_ARRAY_BUFFER,part.buffer);
    glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(V),vertices.data(),GL_STATIC_DRAW);
    out.parts.push_back(part);
}
}

bool loadModel(AAssetManager* manager,const char* path,ModelAsset& out) {
    std::vector<unsigned char> bytes;
    if(!readAsset(manager,path,bytes)) return false;
    cgltf_options options{};
    cgltf_data* data=nullptr;
    cgltf_result result=cgltf_parse(&options,bytes.data(),bytes.size(),&data);
    if(result!=cgltf_result_success || !data) {
        ASSET_ERR("GLB parse failed (%d): %s",(int)result,path);
        return false;
    }
    result=cgltf_load_buffers(&options,data,nullptr);
    if(result!=cgltf_result_success) {
        ASSET_ERR("GLB buffer load failed (%d): %s",(int)result,path);
        cgltf_free(data);
        return false;
    }
    std::unordered_map<const cgltf_image*,GLuint> textureCache;
    for(cgltf_size m=0;m<data->meshes_count;m++) {
        const cgltf_mesh& mesh=data->meshes[m];
        for(cgltf_size p=0;p<mesh.primitives_count;p++)
            appendPrimitive(&mesh.primitives[p],out,textureCache);
    }
    cgltf_free(data);
    out.loaded=!out.parts.empty();
    ASSET_LOG("Loaded %s parts=%d",path,(int)out.parts.size());
    return out.loaded;
}

void releaseModel(ModelAsset& model) {
    for(auto& part:model.parts) {
        if(part.buffer) glDeleteBuffers(1,&part.buffer);
        if(part.texture) glDeleteTextures(1,&part.texture);
    }
    model.parts.clear();
    model.loaded=false;
}
}
