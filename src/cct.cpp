#include "cct/cct.h"
#include "lego/brick_assembly/brick_definition.h"
#include "havok/reader/hkx_reader.h"
#include "havok/writer/hkx_writer.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>

namespace cct {
namespace {
using namespace lu::assets;
using Hkx::ShapeType;
using Hkx::ShapeInfo;
using V=BrickVector;
using Error=std::runtime_error;

// LU 7.1 box shapes add this convex radius to the XML half-extents.
constexpr float margin=0.0099f;
// The 7.1 list has eight 32-bit child enable words.
constexpr size_t capacity=8*32;

Hkx::Vector4 vec(V v) { return {v[0],v[1],v[2],0}; }
bool same(Hkx::Vector4 a,Hkx::Vector4 b) {
    return a.x==b.x && a.y==b.y && a.z==b.z;
}

struct Bounds {
    V low{}, high{};
    bool empty=true;
    void add(const BrickTransform& t,V half,float r) {
        for (int i=0;i<3;++i) {
            float extent=r+std::abs(t.a[i])*half[0]+std::abs(t.b[i])*half[1]+std::abs(t.c[i])*half[2];
            float a=t.t[i]-extent,b=t.t[i]+extent;
            if (!std::isfinite(a) || !std::isfinite(b) || !(a<b)) throw Error("invalid bounds");
            low[i]=empty?a:std::min(low[i],a);
            high[i]=empty?b:std::max(high[i],b);
        }
        empty=false;
    }

    void finish(Hkx::RigidBodyInfo& body) const {
        V center,half,far;
        for (int i=0;i<3;++i) {
            center[i]=low[i]*.5f+high[i]*.5f;
            half[i]=std::max(center[i]-low[i],high[i]-center[i]);
            if (center[i]-half[i]>low[i] || center[i]+half[i]<high[i])
                half[i]=std::nextafter(half[i],INFINITY);
            far[i]=std::max(std::abs(low[i]),std::abs(high[i]));
        }
        body.shape.listAabbCenter=vec(center);
        body.shape.listAabbHalfExtents=vec(half);
        body.motion.motionState.objectRadius=std::hypot(far[0],far[1],far[2]);
        if (!std::isfinite(body.motion.motionState.objectRadius)) throw Error("invalid body radius");
    }
};

// A convex transform must be rigid. LDD saves rounded single precision matrices.
void check_frame(const BrickTransform& t) {
    auto dot=[](V a,V b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
    auto [a,b,c,p]=t;
    V cross{a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
    constexpr float tolerance=1e-3f;
    for (float error:{dot(a,a)-1,dot(b,b)-1,dot(c,c)-1,dot(a,b),dot(a,c),dot(b,c),dot(cross,c)-1})
        if (!(std::abs(error)<tolerance)) throw Error("non-rigid part transform");
}

void append(Hkx::RigidBodyInfo& body, Bounds& bounds,const BrickTransform& bone,const BrickCollider& def) {
    auto t=bone.compose(def.frame);
    auto& wrapper=body.shape.children.emplace_back();
    wrapper.type=ShapeType::ConvexTransform;
    wrapper.childTransform={vec(t.a),vec(t.b),vec(t.c),vec(t.t)};
    auto& child=wrapper.children.emplace_back();
    child.type=def.kind==BrickCollider::Box?ShapeType::Box:ShapeType::Sphere;
    child.halfExtents=vec(def.half_extents);
    wrapper.radius=child.radius=def.kind==BrickCollider::Box?margin:def.radius+margin;
    bounds.add(t,def.half_extents,child.radius);
}

void count(const ShapeInfo& s,Stats& stats) {
    switch (s.type) {
        case ShapeType::List: case ShapeType::ConvexTransform:
        case ShapeType::ConvexTranslate: case ShapeType::Transform: break;
        case ShapeType::Mopp:
            ++stats.trees;
            if (s.moppCode) stats.code_bytes+=s.moppCode->data.size();
            break;
        case ShapeType::Box: ++stats.boxes; break;
        case ShapeType::Sphere: ++stats.spheres; break;
        default: ++stats.other_shapes;
    }
    for (const auto& child:s.children) count(child,stats);
}

Stats verify(Bytes bytes,const std::vector<Hkx::RigidBodyInfo>* expected) {
    auto file=Hkx::HkxFile{}.Parse(bytes.data(),bytes.size());
    if (!file.success) throw Error("HKX: "+file.error);
    Stats stats;
    stats.bodies=file.rigidBodies.size();
    for (const auto& body:file.rigidBodies) count(body.shape,stats);
    if (!expected) return stats;
    if (file.fileVersion!=7 || file.pointerSize!=4 || file.havokVersion!="Havok-7.1.0-r1" ||
        file.physicsData.size()!=1 || file.physicsData[0].systems.size()!=1 ||
        !file.physicsData[0].systems[0].active || stats.bodies!=expected->size())
        throw Error("HKX readback: physics system mismatch");
    const auto& bodies=file.physicsData[0].systems[0].rigidBodies;
    if (bodies.size()!=expected->size()) throw Error("HKX readback: body count");
    for (size_t i=0;i<bodies.size();++i) {
        const auto& body=bodies[i];
        const auto& list=body.shape;
        const auto& original=expected->at(i).shape;
        if (body.motion.type!=Hkx::MotionType::Fixed || body.mass!=0 || body.material.responseType!=1 ||
            list.type!=ShapeType::List || list.numDisabledChildren || list.children.size()!=original.children.size() ||
            !same(list.listAabbCenter,original.listAabbCenter) || !same(list.listAabbHalfExtents,original.listAabbHalfExtents))
            throw Error("HKX readback: compound mismatch");
        for (size_t j=0;j<list.children.size();++j) {
            const auto& a=list.children[j];
            const auto& b=original.children[j];
            const auto& u=a.childTransform;
            const auto& v=b.childTransform;
            if (a.type!=b.type || a.children.size()!=1 || a.radius!=b.radius ||
                !same(u.translation,v.translation) || !same(u.col0,v.col0) || !same(u.col1,v.col1) || !same(u.col2,v.col2) ||
                a.children[0].type!=b.children[0].type || a.children[0].radius!=b.children[0].radius ||
                !same(a.children[0].halfExtents,b.children[0].halfExtents))
                throw Error("HKX readback: primitive mismatch");
        }
    }
    return stats;
}
}

Stats inspect(Bytes bytes) { return verify(bytes,nullptr); }

Result build(Bytes source,Bytes database) {
    constexpr size_t maxBytes=64u<<20;
    auto xml=brick_xml(source,maxBytes);
    auto file=placed_bricks(xml);
    if (file.format!=LxfmlFormat::Bricks || file.bricks.empty()) throw Error("expected LXFML Bricks");
    std::map<int,std::vector<BrickCollider>> designs;
    Hkx::ParseResult physics;
    auto& bodies=physics.physicsData.emplace_back().systems.emplace_back().rigidBodies;
    Bounds bounds;
    Result result;
    for (const auto& brick:file.bricks) for (const auto& part:brick.parts) {
        try {
            if (part.bones.size()!=1) throw Error("expected one rigid bone");
            auto bone=bone_transform(part.bones.front());
            check_frame(bone);
            auto [it,fresh]=designs.try_emplace(part.design_id);
            if (fresh) {
                it->second=brick_colliders(brick_definition(database,part.design_id,maxBytes));
                if (it->second.empty()) throw Error("no authored collision");
            }
            for (const auto& def:it->second) {
                if (bodies.empty() || bodies.back().shape.children.size()==capacity) {
                    if (!bodies.empty()) bounds.finish(bodies.back());
                    bounds={};
                    auto& body=bodies.emplace_back();
                    body.motion.type=Hkx::MotionType::Fixed;
                    body.material.responseType=1;
                    body.shape.type=ShapeType::List;
                }
                append(bodies.back(),bounds,bone,def);
            }
            ++result.parts;
        } catch (const std::exception& e) {
            throw Error("part "+std::to_string(part.ref_id)+" design "+std::to_string(part.design_id)+": "+e.what());
        }
    }
    if (bodies.empty()) throw Error("empty collision");
    bounds.finish(bodies.back());
    Hkx::HkxWriter writer;
    result.hkx=writer.Encode(physics);
    if (result.hkx.empty()) throw Error(writer.GetError());
    result.stats=verify(result.hkx,&bodies);
    return result;
}
} // namespace cct
