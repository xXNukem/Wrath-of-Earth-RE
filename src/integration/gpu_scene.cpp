#include "integration/gpu_scene.h"
#include "resources/level.h"
#include "resources/panorama.h"
#include <algorithm>
#include <stdexcept>

namespace woe {
using namespace vortex;
namespace {
constexpr unsigned width=1024, tileBankHeight=1024;
constexpr unsigned skyY=2*tileBankHeight;
constexpr gpu::PlaneTile skyTile{0,skyY,Panorama::stride,scene_height/2};
constexpr gpu::PlaneTile fillTile{Panorama::stride,skyY,1,1};

gpu::PlaneTile tile(int slot,bool ceiling) {
    if (slot<0) return fillTile;
    return {unsigned(slot%16)*64,unsigned(slot/16)*64+(ceiling ? tileBankHeight : 0),64,64};
}
void check(bool valid) {
    if (!valid) throw std::runtime_error(SDL_GetError());
}
}

GpuScene::GpuScene(SDL_GPUDevice* device,const TextureSlots& textures,const PlaneTables& tables,
                   const Panorama& sky,Viewport view)
    : device_(device),planeAtlas_(device),wallAtlas_(device),planes_(device),walls_(device),view_(view),rows_(view.horizon()),ranges_(view.width()) {
    std::vector<Uint32> wall(width*tileBankHeight);
    std::vector<Uint32> plane(width*(skyY+scene_height/2));
    for (unsigned slot=0;slot<textures.size();++slot) {
        if (!textures[slot]) continue;
        const auto t=tile(slot,false);
        for (unsigned i=0;i<4096;++i) {
            const auto index=textures[slot]->indices[i];
            const auto color=tables.colors[index];
            wall[slot*4096+i]=color;
            const auto pos=(t.y+i/64)*width+t.x+i%64;
            plane[pos]=color;
            plane[pos+tileBankHeight*width]=index ? color : color & ~255u;
        }
    }
    for (unsigned y=0;y<skyTile.height;++y)
        for (unsigned x=0;x<skyTile.width;++x)
            plane[(skyY+y)*width+x]=tables.colors[sky.pixels()[y*Panorama::stride+x]];
    plane[skyY*width+fillTile.x]=tables.colors[255];
    check(planeAtlas_.initializeSamples(width,skyY+scene_height/2,plane));
    check(wallAtlas_.initializeSamples(width,tileBankHeight,wall));
    check(planes_.initializeHorizontalSpans(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM));
    check(walls_.initializeVerticalSpans(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM));
    for (auto& row:rows_) row.reserve(scene_width);
    horizontal_.reserve(scene_width*scene_height/2);
}

void GpuScene::begin(CameraPose pose) {
    skyOrigin_=(4095-(pose.heading&4095))>>3;
    for (auto& row:rows_) row.clear();
}

void GpuScene::plane_interval(void* context,const PlaneInterval& interval) {
    auto& scene=*static_cast<GpuScene*>(context);
    auto& row=scene.rows_[interval.row];
    const auto view=scene.view_;
    const int top=view.horizon()-1-interval.row;
    // At 1x each plane sample covers a VGA pair. At higher scales advance UV
    // every pixel; split at panorama texel boundaries for exact integer wrap.
    for (int x=interval.begin;x<interval.end;) {
        const int group=2*view.scale;
        const int end=view.scale==1 ? x+2 : std::min(interval.end,x+group-x%group);
        const gpu::HorizontalUV uv{int(std::uint16_t(interval.x+x*interval.dx))*64,
                                  int(std::uint16_t(interval.y+x*interval.dy))*64,
                                  view.scale==1 ? 0 : interval.dx*64,
                                  view.scale==1 ? 0 : interval.dy*64};
        const gpu::HorizontalUV skyUV{int(scene.skyOrigin_+x/group)*65536,(top/view.scale)*65536,0,0};
        row.push_back({top,x,end,x,tile(interval.ceilingSlot,true),skyTile,uv,skyUV});
        row.push_back({view.horizon()+interval.row,x,end,x,tile(interval.floorSlot,false),{},uv,{}});
        x=end;
    }
}

void GpuScene::draw(SDL_GPUTexture* target,const Level& level,const std::vector<WallHit>& hits,
                    const std::vector<SecondaryColumn>& columns) {
    horizontal_.clear();
    for (const auto& row:rows_) horizontal_.insert(horizontal_.end(),row.begin(),row.end());
    vertical_.clear();
    for (int x=0;x<view_.width();++x) {
        const auto first=unsigned(vertical_.size());
        const auto& hit=hits[x];
        for (unsigned i=0;i<columns[x].count;++i) {
            const auto& h=columns[x].hits[i];
            if (h.depth<=0) continue;
            const int scale=h.depth==hit.depth ? hit.scale : view_.scale*0x5b0000/h.depth;
            if (auto span=secondary_span(scale,h.boundary,secondary_texel_offset(level,h),view_.scale))
                vertical_.push_back(*span);
        }
        if (hit.kind) {
            const int size=hit.scale+view_.scale, extent=std::min(size,view_.horizon());
            const int divisor=size+(size<32*view_.scale ? view_.scale : 0), phase=size<32*view_.scale ? 32 : 31;
            const unsigned offset=hit.slot*4096+hit.column*64;
            vertical_.push_back({view_.horizon()-extent,view_.horizon(),view_.horizon()-1,32*divisor-1-phase,32,divisor,offset});
            vertical_.push_back({view_.horizon(),view_.horizon()+extent,view_.horizon(),phase,32,divisor,offset+32});
        }
        ranges_[x]={first,unsigned(vertical_.size())-first};
    }
    check(planes_.prepareHorizontalSpans(view_.width(),view_.height(),horizontal_.data(),horizontal_.size(),planeAtlas_));
    check(walls_.prepareVerticalSpans(view_.width(),view_.height(),ranges_.data(),vertical_.data(),vertical_.size(),wallAtlas_));
    auto* cmd=SDL_AcquireGPUCommandBuffer(device_);
    check(cmd);
    if (!planes_.upload(cmd) || !walls_.upload(cmd)) {
        SDL_CancelGPUCommandBuffer(cmd);
        check(false);
    }
    SDL_GPUColorTargetInfo color{};
    color.texture=target;
    color.clear_color.a=1;
    color.load_op=SDL_GPU_LOADOP_CLEAR;
    color.store_op=SDL_GPU_STOREOP_STORE;
    auto* pass=SDL_BeginGPURenderPass(cmd,&color,1,nullptr);
    planes_.drawHorizontalSpans(cmd,pass,planeAtlas_.binding());
    walls_.draw(cmd,pass,wallAtlas_.binding());
    SDL_EndGPURenderPass(pass);
    check(SDL_SubmitGPUCommandBuffer(cmd));
}
}
