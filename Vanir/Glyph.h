#pragma once
namespace Glyph {
enum Kind { Folder, Cube, SceneFile, Document, Camera, Lamp, Brand, Minimize, Maximize, Close };
inline void Draw(ImDrawList* d,ImVec2 a,float s,Kind k,ImU32 c=IM_COL32(202,217,236,255)){
    auto pt=[=](float x,float y){return ImVec2(a.x+x*s,a.y+y*s);};
    float w=(std::max)(1.25f,s*.06f);
    auto line=[&](float x,float y,float u,float v){d->AddLine(pt(x,y),pt(u,v),c,w);};
    switch(k){
    case Lamp:
        c=IM_COL32(255,201,97,255);
        d->AddCircle(pt(.5f,.5f),s*.21f,c,16,w);
        line(.5f,.05f,.5f,.18f);line(.5f,.82f,.5f,.95f);line(.05f,.5f,.18f,.5f);line(.82f,.5f,.95f,.5f);
        line(.18f,.18f,.27f,.27f);line(.73f,.73f,.82f,.82f);line(.18f,.82f,.27f,.73f);line(.73f,.27f,.82f,.18f);break;
    case Brand:
        c=IM_COL32(86,179,255,255);
        line(.14f,.2f,.50f,.84f);line(.50f,.84f,.86f,.2f);
        line(.34f,.2f,.5f,.5f);line(.5f,.5f,.66f,.2f);break;
    case Minimize:line(.27f,.55f,.73f,.55f);break;
    case Maximize:d->AddRect(pt(.29f,.29f),pt(.71f,.71f),c,1,0,w);break;
    case Close:line(.29f,.29f,.71f,.71f);line(.71f,.29f,.29f,.71f);break;
    case Folder:
        d->AddRectFilled(pt(.05f,.16f),pt(.47f,.46f),IM_COL32(197,134,54,255),2);
        d->AddRectFilled(pt(.05f,.28f),pt(.95f,.86f),IM_COL32(241,186,91,255),2);
        line(.15f,.4f,.85f,.4f);break;
    case Cube:
        c=IM_COL32(99,189,255,255);
        for(float x:{.1f,.9f}){line(.5f,.06f,x,.27f);line(x,.27f,x,.72f);line(x,.72f,.5f,.94f);line(x,.27f,.5f,.49f);}
        line(.5f,.49f,.5f,.94f);break;
    case Camera:d->AddRect(pt(.05f,.25f),pt(.63f,.75f),c,2,0,w);
        d->AddTriangleFilled(pt(.56f,.5f),pt(.94f,.22f),pt(.94f,.78f),c);break;
    default:
        if(k==SceneFile)c=IM_COL32(102,219,169,255);
        d->AddRect(pt(.15f,.06f),pt(.85f,.94f),c,2,0,w);
        line(.3f,.33f,.7f,.33f);line(.3f,.53f,.7f,.53f);break;
    }
}
}