#include "world_assets.hpp"

#include <android/asset_manager.h>
#include <android/log.h>
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <utility>
#include <vector>

#define CGLTF_IMPLEMENTATION
#include "third_party/cgltf.h"
#define STB_IMAGE_IMPLEMENTATION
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

namespace pw {
namespace {
void multiply4(float*out,const float*a,const float*b){
    for(int col=0;col<4;col++)for(int row=0;row<4;row++)
        out[col*4+row]=a[row]*b[col*4]+a[4+row]*b[col*4+1]+a[8+row]*b[col*4+2]+a[12+row]*b[col*4+3];
}
bool inverse4(const float*m,float*out){
    float a[4][8]{};
    for(int r=0;r<4;r++)for(int c=0;c<4;c++)a[r][c]=m[c*4+r];
    for(int r=0;r<4;r++)a[r][4+r]=1.f;
    for(int c=0;c<4;c++){
        int pivot=c;
        for(int r=c+1;r<4;r++)if(std::fabs(a[r][c])>std::fabs(a[pivot][c]))pivot=r;
        if(std::fabs(a[pivot][c])<1e-9f)return false;
        if(pivot!=c)for(int k=0;k<8;k++)std::swap(a[pivot][k],a[c][k]);
        const float d=a[c][c];for(int k=0;k<8;k++)a[c][k]/=d;
        for(int r=0;r<4;r++)if(r!=c){const float q=a[r][c];for(int k=0;k<8;k++)a[r][k]-=q*a[c][k];}
    }
    for(int r=0;r<4;r++)for(int col=0;col<4;col++)out[col*4+r]=a[r][4+col];
    return true;
}
void composeTRS(const CharacterNode&n,float*m){
    const float x=n.rotation[0],y=n.rotation[1],z=n.rotation[2],w=n.rotation[3];
    const float x2=x+x,y2=y+y,z2=z+z;
    const float xx=x*x2,xy=x*y2,xz=x*z2,yy=y*y2,yz=y*z2,zz=z*z2;
    const float wx=w*x2,wy=w*y2,wz=w*z2;
    m[0]=(1.f-(yy+zz))*n.scale[0];m[1]=(xy+wz)*n.scale[0];m[2]=(xz-wy)*n.scale[0];m[3]=0.f;
    m[4]=(xy-wz)*n.scale[1];m[5]=(1.f-(xx+zz))*n.scale[1];m[6]=(yz+wx)*n.scale[1];m[7]=0.f;
    m[8]=(xz+wy)*n.scale[2];m[9]=(yz-wx)*n.scale[2];m[10]=(1.f-(xx+yy))*n.scale[2];m[11]=0.f;
    m[12]=n.translation[0];m[13]=n.translation[1];m[14]=n.translation[2];m[15]=1.f;
}
void slerp4(const float*a,const float*b,float t,float*out){
    float dot=a[0]*b[0]+a[1]*b[1]+a[2]*b[2]+a[3]*b[3];
    float target[4]={b[0],b[1],b[2],b[3]};
    if(dot<0.f){dot=-dot;for(int i=0;i<4;i++)target[i]=-target[i];}
    if(dot>.9995f){
        float length=0.f;for(int i=0;i<4;i++){out[i]=a[i]+t*(target[i]-a[i]);length+=out[i]*out[i];}
        length=std::sqrt(std::max(length,1e-12f));for(int i=0;i<4;i++)out[i]/=length;return;
    }
    const float theta=std::acos(std::clamp(dot,-1.f,1.f)),sinTheta=std::sin(theta);
    const float wa=std::sin((1.f-t)*theta)/sinTheta,wb=std::sin(t*theta)/sinTheta;
    for(int i=0;i<4;i++)out[i]=a[i]*wa+target[i]*wb;
}
void calculateWorld(CharacterAsset&character,int index,std::vector<uint8_t>&done){
    if(done[(size_t)index])return;
    CharacterNode&node=character.nodes[(size_t)index];
    float local[16];composeTRS(node,local);
    if(node.parent>=0){
        calculateWorld(character,node.parent,done);
        multiply4(node.world,character.nodes[(size_t)node.parent].world,local);
    }else std::copy(local,local+16,node.world);
    done[(size_t)index]=1;
}
const cgltf_accessor* characterAttribute(const cgltf_primitive*p,cgltf_attribute_type type){
    for(cgltf_size i=0;i<p->attributes_count;i++)
        if(p->attributes[i].type==type&&p->attributes[i].index==0)return p->attributes[i].data;
    return nullptr;
}
bool allowedKnightAttachment(const cgltf_node&node){
    if(!node.name)return false;
    return std::strcmp(node.name,"Knight_Helmet")==0||
           std::strcmp(node.name,"Knight_Cape")==0||
           std::strcmp(node.name,"Round_Shield")==0||
           std::strcmp(node.name,"1H_Sword")==0;
}
}
bool loadCharacter(AAssetManager*manager,const char*path,CharacterAsset&out){
    releaseCharacter(out);
    std::vector<unsigned char> bytes;
    if(!readAsset(manager,path,bytes))return false;
    cgltf_options options{};cgltf_data*data=nullptr;
    cgltf_result result=cgltf_parse(&options,bytes.data(),bytes.size(),&data);
    if(result!=cgltf_result_success||!data){ASSET_ERR("Character GLB parse failed: %s",path);return false;}
    result=cgltf_load_buffers(&options,data,nullptr);
    if(result!=cgltf_result_success){cgltf_free(data);ASSET_ERR("Character GLB buffers failed: %s",path);return false;}

    out.nodes.resize(data->nodes_count);
    for(cgltf_size i=0;i<data->nodes_count;i++){
        const cgltf_node&src=data->nodes[i];CharacterNode&dst=out.nodes[i];
        if(src.name)dst.name=src.name;
        dst.parent=src.parent?(int)(src.parent-data->nodes):-1;
        if(src.has_translation)std::copy(src.translation,src.translation+3,dst.baseTranslation);
        if(src.has_rotation)std::copy(src.rotation,src.rotation+4,dst.baseRotation);
        if(src.has_scale)std::copy(src.scale,src.scale+3,dst.baseScale);
        std::copy(dst.baseTranslation,dst.baseTranslation+3,dst.translation);
        std::copy(dst.baseRotation,dst.baseRotation+4,dst.rotation);
        std::copy(dst.baseScale,dst.baseScale+3,dst.scale);
    }
    out.skins.resize(data->skins_count);
    for(cgltf_size i=0;i<data->skins_count;i++){
        const cgltf_skin&src=data->skins[i];CharacterSkin&dst=out.skins[i];
        for(cgltf_size j=0;j<src.joints_count;j++)dst.joints.push_back((int)(src.joints[j]-data->nodes));
        dst.inverseBind.resize(src.joints_count*16);
        for(cgltf_size j=0;j<src.joints_count;j++){
            float matrix[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
            if(src.inverse_bind_matrices)cgltf_accessor_read_float(src.inverse_bind_matrices,j,matrix,16);
            std::copy(matrix,matrix+16,dst.inverseBind.begin()+j*16);
        }
    }

    std::unordered_map<const cgltf_image*,GLuint> textureCache;
    for(cgltf_size ni=0;ni<data->nodes_count;ni++){
        const cgltf_node&node=data->nodes[ni];
        if(!node.mesh)continue;
        const bool isSkinned=node.skin!=nullptr;
        if(!isSkinned&&!allowedKnightAttachment(node))continue;
        const int skinIndex=node.skin?(int)(node.skin-data->skins):-1;
        for(cgltf_size pi=0;pi<node.mesh->primitives_count;pi++){
            const cgltf_primitive&primitive=node.mesh->primitives[pi];
            if(primitive.type!=cgltf_primitive_type_triangles)continue;
            const cgltf_accessor*positions=characterAttribute(&primitive,cgltf_attribute_type_position);
            const cgltf_accessor*normals=characterAttribute(&primitive,cgltf_attribute_type_normal);
            const cgltf_accessor*colors=characterAttribute(&primitive,cgltf_attribute_type_color);
            const cgltf_accessor*uvs=characterAttribute(&primitive,cgltf_attribute_type_texcoord);
            const cgltf_accessor*joints=characterAttribute(&primitive,cgltf_attribute_type_joints);
            const cgltf_accessor*weights=characterAttribute(&primitive,cgltf_attribute_type_weights);
            if(!positions||(isSkinned&&(!joints||!weights)))continue;
            float factor[4]={1.f,1.f,1.f,1.f};const cgltf_image*image=nullptr;
            if(primitive.material&&primitive.material->has_pbr_metallic_roughness){
                const auto&pbr=primitive.material->pbr_metallic_roughness;
                for(int k=0;k<4;k++)factor[k]=pbr.base_color_factor[k];
                if(pbr.base_color_texture.texture)image=pbr.base_color_texture.texture->image;
            }
            GLuint texture=0;
            if(image){
                auto it=textureCache.find(image);
                if(it!=textureCache.end())texture=it->second;
                else{texture=makeTexture(image);textureCache.emplace(image,texture);if(texture)out.textures.push_back(texture);}
            }
            const cgltf_size indexCount=primitive.indices?primitive.indices->count:positions->count;
            const cgltf_size triCount=indexCount/3;
            if(triCount==0||triCount>100000)continue;
            std::vector<V>vertices;vertices.reserve((size_t)triCount*3);
            for(cgltf_size ti=0;ti<triCount;ti++){
                V tv[3]{};bool valid=true;
                for(int corner=0;corner<3;corner++){
                    const cgltf_size stream=ti*3+(cgltf_size)corner;
                    const cgltf_size vi=primitive.indices?cgltf_accessor_read_index(primitive.indices,stream):stream;
                    float p[4]={0,0,0,1},n[4]={0,1,0,0},col[4]={1,1,1,1},uv[4]={0,0,0,0},w[4]={0,0,0,0};
                    cgltf_uint j[4]={0,0,0,0};
                    if(!cgltf_accessor_read_float(positions,vi,p,3)){valid=false;break;}
                    if(normals)cgltf_accessor_read_float(normals,vi,n,3);
                    if(colors)cgltf_accessor_read_float(colors,vi,col,4);
                    if(uvs)cgltf_accessor_read_float(uvs,vi,uv,2);
                    if(isSkinned&&(!cgltf_accessor_read_uint(joints,vi,j,4)||!cgltf_accessor_read_float(weights,vi,w,4))){valid=false;break;}
                    V v{p[0],p[1],p[2],n[0],n[1],n[2],col[0]*factor[0],col[1]*factor[1],col[2]*factor[2],uv[0],uv[1]};
                    float total=0.f;
                    if(isSkinned){
                        for(int k=0;k<4;k++){v.joints[k]=(uint16_t)std::min<cgltf_uint>(j[k],65535u);v.weights[k]=std::max(0.f,w[k]);total+=v.weights[k];}
                        if(total<1e-5f){v.joints[0]=0;v.weights[0]=1.f;}else for(float&weight:v.weights)weight/=total;
                    }else{
                        v.joints[0]=0;v.weights[0]=1.f;
                    }
                    tv[corner]=v;
                }
                if(!valid)continue;
                if(!normals){
                    const float ux=tv[1].x-tv[0].x,uy=tv[1].y-tv[0].y,uz=tv[1].z-tv[0].z;
                    const float vx=tv[2].x-tv[0].x,vy=tv[2].y-tv[0].y,vz=tv[2].z-tv[0].z;
                    const float nx=uy*vz-uz*vy,ny=uz*vx-ux*vz,nz=ux*vy-uy*vx;
                    const float q=std::max(.0001f,std::sqrt(nx*nx+ny*ny+nz*nz));
                    for(auto&v:tv){v.nx=nx/q;v.ny=ny/q;v.nz=nz/q;}
                }
                vertices.insert(vertices.end(),tv,tv+3);
            }
            if(vertices.empty())continue;
            CharacterPart part{};part.count=(GLsizei)vertices.size();part.texture=texture;
            part.nodeIndex=(int)ni;part.skinIndex=skinIndex;
            glGenBuffers(1,&part.buffer);glBindBuffer(GL_ARRAY_BUFFER,part.buffer);
            glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(V),vertices.data(),GL_STATIC_DRAW);
            out.parts.push_back(part);
        }
    }

    for(cgltf_size ai=0;ai<data->animations_count;ai++){
        const cgltf_animation&src=data->animations[ai];
        const bool idle=(src.name&&std::strcmp(src.name,"Idle")==0);
        const bool walk=(src.name&&(std::strcmp(src.name,"Walking_A")==0||std::strcmp(src.name,"Walk")==0));
        const bool run=(src.name&&(std::strcmp(src.name,"Running_A")==0||std::strcmp(src.name,"Run")==0));
        const bool attackChop=(src.name&&std::strcmp(src.name,"1H_Melee_Attack_Chop")==0);
        const bool attackSlice=(src.name&&std::strcmp(src.name,"1H_Melee_Attack_Slice_Diagonal")==0);
        const bool reload=(src.name&&std::strcmp(src.name,"1H_Ranged_Reload")==0);
        const bool shoot=(src.name&&std::strcmp(src.name,"1H_Ranged_Shoot")==0);
        const bool block=(src.name&&std::strcmp(src.name,"Blocking")==0);
        const bool cheer=(src.name&&std::strcmp(src.name,"Cheer")==0);
        const bool death=(src.name&&std::strcmp(src.name,"Death_A")==0);
        const bool hit=(src.name&&std::strcmp(src.name,"Hit_A")==0);
        if(!idle&&!walk&&!run&&!attackChop&&!attackSlice&&!reload&&!shoot&&!block&&!cheer&&!death&&!hit)continue;
        AnimationClip clip;clip.name=src.name?src.name:"";clip.duration=0.f;
        for(cgltf_size ci=0;ci<src.channels_count;ci++){
            const cgltf_animation_channel&channel=src.channels[ci];
            if(!channel.target_node||!channel.sampler||!channel.sampler->input||!channel.sampler->output)continue;
            int pathType=-1,components=3;
            if(channel.target_path==cgltf_animation_path_type_translation)pathType=0;
            else if(channel.target_path==cgltf_animation_path_type_rotation){pathType=1;components=4;}
            else if(channel.target_path==cgltf_animation_path_type_scale)pathType=2;
            if(pathType<0)continue;
            AnimationChannel track;track.nodeIndex=(int)(channel.target_node-data->nodes);
            track.path=pathType;track.components=components;
            const cgltf_accessor*input=channel.sampler->input;
            const cgltf_accessor*outputValues=channel.sampler->output;
            track.times.resize(input->count);
            track.values.resize((size_t)input->count*(size_t)components);
            for(cgltf_size k=0;k<input->count;k++){
                float time=0.f;cgltf_accessor_read_float(input,k,&time,1);
                track.times[k]=time;clip.duration=std::max(clip.duration,time);
                cgltf_accessor_read_float(outputValues,k,track.values.data()+k*(size_t)components,components);
            }
            if(!track.times.empty())clip.channels.push_back(std::move(track));
        }
        if(!clip.channels.empty()){
            const int index=(int)out.clips.size();
            if(idle&&(out.idleClip<0||clip.name.find("Idle_Neutral")!=std::string::npos))out.idleClip=index;
            if(walk)out.walkClip=index;
            if(run)out.runClip=index;
            if(attackChop)out.attackChopClip=index;
            if(attackSlice)out.attackSliceClip=index;
            if(reload)out.reloadClip=index;
            if(shoot)out.shootClip=index;
            if(block)out.blockClip=index;
            if(cheer)out.cheerClip=index;
            if(death)out.deathClip=index;
            if(hit)out.hitClip=index;
            out.clips.push_back(std::move(clip));
        }
    }
    cgltf_free(data);
    out.loaded=!out.parts.empty()&&!out.nodes.empty();
    if(out.idleClip<0&&!out.clips.empty())out.idleClip=0;
    ASSET_LOG("Character %s parts=%d nodes=%d clips=%d",path,(int)out.parts.size(),(int)out.nodes.size(),(int)out.clips.size());
    return out.loaded;
}
void updateCharacter(CharacterAsset&character,int clipIndex,float timeSeconds){
    if(!character.loaded)return;
    for(auto&node:character.nodes){
        std::copy(node.baseTranslation,node.baseTranslation+3,node.translation);
        std::copy(node.baseRotation,node.baseRotation+4,node.rotation);
        std::copy(node.baseScale,node.baseScale+3,node.scale);
    }
    if(clipIndex>=0&&clipIndex<(int)character.clips.size()){
        const AnimationClip&clip=character.clips[(size_t)clipIndex];
        const float t=(clip.duration>0.f)?std::fmod(std::max(0.f,timeSeconds),clip.duration):0.f;
        for(const auto&track:clip.channels){
            if(track.nodeIndex<0||track.nodeIndex>=(int)character.nodes.size()||track.times.empty())continue;
            size_t hi=0;
            while(hi<track.times.size()&&track.times[hi]<t)hi++;
            const size_t lo=hi==0?0:hi-1;
            const size_t next=std::min(hi,track.times.size()-1);
            const float span=track.times[next]-track.times[lo];
            const float blend=span>1e-6f?std::clamp((t-track.times[lo])/span,0.f,1.f):0.f;
            const float*a=track.values.data()+lo*(size_t)track.components;
            const float*b=track.values.data()+next*(size_t)track.components;
            CharacterNode&node=character.nodes[(size_t)track.nodeIndex];
            float*target=track.path==0?node.translation:(track.path==1?node.rotation:node.scale);
            if(track.path==1)slerp4(a,b,blend,target);
            else for(int k=0;k<track.components;k++)target[k]=a[k]+(b[k]-a[k])*blend;
        }
    }
    std::vector<uint8_t>done(character.nodes.size(),0);
    for(size_t i=0;i<character.nodes.size();i++)calculateWorld(character,(int)i,done);
}
void rebuildCharacterPose(CharacterAsset&character){
    if(!character.loaded)return;
    std::vector<uint8_t>done(character.nodes.size(),0);
    for(size_t i=0;i<character.nodes.size();i++)calculateWorld(character,(int)i,done);
}
void getCharacterSkinPalette(const CharacterAsset&character,int skinIndex,int meshNodeIndex,float out64x16[64*16]){
    const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    for(int i=0;i<64;i++)std::copy(identity,identity+16,out64x16+i*16);
    if(skinIndex<0||skinIndex>=(int)character.skins.size()||meshNodeIndex<0||meshNodeIndex>=(int)character.nodes.size())return;
    const CharacterSkin&skin=character.skins[(size_t)skinIndex];
    float inverseMesh[16];
    if(!inverse4(character.nodes[(size_t)meshNodeIndex].world,inverseMesh))return;
    const size_t count=std::min((size_t)64,skin.joints.size());
    for(size_t i=0;i<count;i++){
        const int jointIndex=skin.joints[i];
        if(jointIndex<0||jointIndex>=(int)character.nodes.size())continue;
        float jointBind[16],palette[16];
        multiply4(jointBind,character.nodes[(size_t)jointIndex].world,skin.inverseBind.data()+i*16);
        multiply4(palette,inverseMesh,jointBind);
        std::copy(palette,palette+16,out64x16+i*16);
    }
}
void releaseCharacter(CharacterAsset&character){
    for(auto&part:character.parts)if(part.buffer)glDeleteBuffers(1,&part.buffer);
    for(GLuint texture:character.textures)if(texture)glDeleteTextures(1,&texture);
    character.parts.clear();character.nodes.clear();character.skins.clear();character.clips.clear();character.textures.clear();
    character.loaded=false;character.idleClip=character.walkClip=character.runClip=-1;
    character.attackChopClip=character.attackSliceClip=-1;
    character.reloadClip=character.shootClip=character.blockClip=-1;
    character.cheerClip=character.deathClip=character.hitClip=-1;
}

}
