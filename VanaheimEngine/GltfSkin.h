#pragma once
#include "Skeleton.h"
#include "../Libs/cgltf/cgltf.h"
#include <memory>

namespace Skeletal
{
// Flatten only the skin's ancestry. JOINTS_0 indexes the skin, not the node table.
inline std::shared_ptr<Rig> DecodeSkin(const cgltf_data& data,const cgltf_skin& skin,
                                      const cgltf_primitive& prim,size_t count)
{
    Check(count>0 && count<=100000 && skin.joints_count && skin.joints_count<=128 &&
          !prim.targets_count && data.animations_count<=32,"Unsupported skin size or morph targets");
    auto result=std::make_shared<Rig>();
    auto& rig=*result;
    std::vector<const cgltf_node*> nodes;
    auto find=[&](const cgltf_node* node){
        auto it=std::find(nodes.begin(),nodes.end(),node);
        return it==nodes.end()?-1:static_cast<int>(it-nodes.begin());
    };
    std::vector<uint16_t> remap;
    auto* matrices=skin.inverse_bind_matrices;
    if(matrices)Check(matrices->type==cgltf_type_mat4 && matrices->component_type==cgltf_component_type_r_32f &&
        matrices->count>=skin.joints_count && !matrices->is_sparse,"Invalid inverse bind matrices");
    for(size_t i=0;i<skin.joints_count;++i){
        auto* joint=skin.joints[i];
        Check(joint!=nullptr,"Missing joint");
        std::vector<const cgltf_node*> chain;
        for(auto* node=joint;node && find(node)<0;node=node->parent){
            Check(chain.size()+nodes.size()<128 && !node->has_matrix,"Use at most 128 TRS nodes per skeleton");
            chain.push_back(node);
        }
        while(!chain.empty()){
            const auto* node=chain.back();
            chain.pop_back();
            auto& bone=rig.bones.emplace_back();
            bone.parent=find(node->parent);
            if(node->has_translation)std::copy_n(node->translation,3,bone.rest.t.begin());
            if(node->has_rotation)std::copy_n(node->rotation,4,bone.rest.q.begin());
            if(node->has_scale)std::copy_n(node->scale,3,bone.rest.s.begin());
            nodes.push_back(node);
        }
        const auto id=static_cast<uint16_t>(find(joint));
        Check(std::find(remap.begin(),remap.end(),id)==remap.end(),"Duplicate joint");
        remap.push_back(id);
        if(matrices){
            float m[16]{};
            Check(cgltf_accessor_read_float(matrices,i,m,16) && m[3]==0 && m[7]==0 && m[11]==0 &&
                m[15]==1,"Expected affine inverse bind matrices");
            for(int r=0;r<3;++r)for(int c=0;c<4;++c)rig.bones[id].inverseBind.row[r][c]=m[c*4+r];
        }
    }
    const auto* joints=cgltf_find_accessor(&prim,cgltf_attribute_type_joints,0);
    const auto* weights=cgltf_find_accessor(&prim,cgltf_attribute_type_weights,0);
    for(size_t i=0;i<prim.attributes_count;++i){
        const auto& a=prim.attributes[i];
        if(a.type==cgltf_attribute_type_joints || a.type==cgltf_attribute_type_weights)
            Check(a.index==0,"Use up to four influences per vertex");
    }
    auto unsignedType=[](cgltf_component_type type){
        return type==cgltf_component_type_r_8u || type==cgltf_component_type_r_16u;
    };
    Check(joints && weights && joints->type==cgltf_type_vec4 && weights->type==cgltf_type_vec4 &&
        joints->count==count && weights->count==count && !joints->is_sparse && !weights->is_sparse &&
        unsignedType(joints->component_type) && !joints->normalized &&
        (weights->component_type==cgltf_component_type_r_32f || (unsignedType(weights->component_type) &&
         weights->normalized)),"Invalid JOINTS_0 or WEIGHTS_0");
    rig.influences.resize(count);
    for(size_t i=0;i<count;++i){
        cgltf_uint ids[4]{};
        auto& w=rig.influences[i];
        Check(cgltf_accessor_read_uint(joints,i,ids,4) &&
            cgltf_accessor_read_float(weights,i,w.weight.data(),4),"Unreadable skin");
        for(int j=0;j<4;++j){
            Check(ids[j]<remap.size(),"Vertex references missing joint");
            w.joint[j]=remap[ids[j]];
        }
    }
    size_t total=0;
    for(size_t i=0;i<data.animations_count;++i){
        const auto& animation=data.animations[i];
        Clip clip;
        clip.name=animation.name?animation.name:"Clip "+std::to_string(i+1);
        for(size_t c=0;c<animation.channels_count;++c){
            const auto& channel=animation.channels[c];
            const int index=find(channel.target_node);
            if(index<0)continue;
            Check(clip.tracks.size()<384 && channel.sampler,"Invalid channel");
            auto& track=clip.tracks.emplace_back();
            track.bone=index;
            switch(channel.target_path){
            case cgltf_animation_path_type_translation:track.path=Translation;break;
            case cgltf_animation_path_type_rotation:track.path=Rotation;break;
            case cgltf_animation_path_type_scale:track.path=Scale;break;
            default:throw std::runtime_error("Expected a TRS channel");
            }
            const auto& s=*channel.sampler;
            track.step=s.interpolation==cgltf_interpolation_type_step;
            Check(track.step || s.interpolation==cgltf_interpolation_type_linear,"Use LINEAR or STEP interpolation");
            Check(s.input && s.output && !s.input->is_sparse && !s.output->is_sparse &&
                s.input->type==cgltf_type_scalar && s.input->component_type==cgltf_component_type_r_32f &&
                s.output->type==(track.path==Rotation?cgltf_type_vec4:cgltf_type_vec3) &&
                s.input->count==s.output->count && s.input->count<=100000-total,"Invalid animation sampler");
            total+=s.input->count;
            track.keys.resize(s.input->count);
            for(size_t k=0;k<track.keys.size();++k){
                auto& key=track.keys[k];
                Check(cgltf_accessor_read_float(s.input,k,&key.time,1) &&
                    cgltf_accessor_read_float(s.output,k,key.value.data(),4),"Unreadable keyframe");
            }
        }
        if(!clip.tracks.empty())rig.clips.push_back(std::move(clip));
    }
    Validate(rig,count);
    return result;
}
}
