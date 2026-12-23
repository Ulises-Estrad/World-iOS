// Keep the normal actor and shader, including the original facial animation
// for Results. Cache a closed cheek from the two immutable guest streams.
// These callbacks and all draw calls run on the same render thread.
namespace Cheek
{
    static const RenderBuffer *vb=nullptr, *ib=nullptr;
    static std::array<SuperMuzzle::Vertex, SuperMuzzle::vertexCount> source{};
    static std::array<uint16_t, SuperMuzzle::indexCount> strip{};
    static SuperMuzzle::Mesh neutralFace;
}

void ObserveCheek(const GuestBuffer &buffer, bool indices)
{
    using namespace Cheek;
    if (!buffer.mappedMemory) return;
    const auto *p=static_cast<const uint8_t*>(buffer.mappedMemory);
    // Confirm the exact SuperSonicRoot stream before using its joint layout.
    // An alternate character mod or an unrelated mesh keeps its own geometry.
    if (indices)
    {
        constexpr uint8_t head[]={0,80,0,79,0,73,0,79,0,72,0,102};
        if (buffer.dataSize!=sizeof(strip) || std::memcmp(p,head,sizeof(head))) return;
        ib=buffer.buffer.get();
        if (!neutralFace.indices.empty()) return;
        const auto *values=reinterpret_cast<const uint16_t*>(p);
        for (size_t i=0; i<strip.size(); ++i) strip[i]=ByteSwap(values[i]);
    }
    else
    {
        constexpr uint8_t head[]={0xbd,0xd7,0xa8,0x5d,0x3f,0x39,0xdf,0x54,0x3d,0x1c,0xe5,0x3c};
        if (buffer.dataSize!=sizeof(source) || std::memcmp(p,head,sizeof(head))) return;
        vb=buffer.buffer.get();
        if (!neutralFace.indices.empty()) return;
        for (auto &v:source)
        {
            for (size_t k=0; k<24; ++k)
                v.a[k]=std::bit_cast<float>(ByteSwap32(reinterpret_cast<const uint32_t*>(p)[k]));
            p+=sizeof(v);
        }
    }
    if (vb && ib) neutralFace=SuperMuzzle::mirroredCheek(source,strip);
}

// Use the same draw path for the host, cached frames and replayed player
// packets. Restore both input views immediately, even within a single pass.
void DrawActorStrip(unsigned count, unsigned start, int base)
{
    using namespace Cheek;
    auto &cmd=g_commandLists[g_frame];
    if (count!=SuperMuzzle::indexCount || start || base ||
        g_vertexBufferViews[0].buffer.ref!=vb || g_indexBufferView.buffer.ref!=ib ||
        neutralFace.indices.empty() || TitanOnResults())
    {
        cmd->drawIndexedInstanced(count,1,start,base,0);
        return;
    }
    auto &upload=g_uploadAllocators[g_frame];
    const auto vsize=uint32_t(neutralFace.vertices.size()*sizeof(SuperMuzzle::Vertex));
    const auto isize=uint32_t(neutralFace.indices.size()*sizeof(uint16_t));
    auto v=upload.allocate<false>(neutralFace.vertices.data(),vsize,16);
    auto i=upload.allocate<false>(neutralFace.indices.data(),isize,4);
    RenderVertexBufferView vertex(v.buffer->at(v.offset),vsize);
    RenderIndexBufferView index(i.buffer->at(i.offset),isize,RenderFormat::R16_UINT);
    cmd->setVertexBuffers(0,&vertex,1,g_inputSlots);
    cmd->setIndexBuffer(&index);
    cmd->drawIndexedInstanced(uint32_t(neutralFace.indices.size()),1,0,0,0);
    cmd->setVertexBuffers(0,g_vertexBufferViews,1,g_inputSlots);
    cmd->setIndexBuffer(&g_indexBufferView);
}

// The shield can hide the player while processing the last boost hit. Preserve
// only the player material packets for this encounter. Bind() recomputes all
// world, joint palette, view and lighting transforms for the current frame.
struct PlayerDraw
{
    unsigned count = 0, start = 0;
    int base = 0;
    PipelineState pipeline;
    SharedConstants shared;
    RenderVertexBufferView vertex;
    RenderInputSlot slot;
    RenderIndexBufferView indices{{},0,RenderFormat::R16_UINT};
    uint32_t vs[0x400], ps[0x380];

    void capture()
    {
        pipeline = g_pipelineState;
        shared = g_sharedConstants;
        vertex = g_vertexBufferViews[0];
        slot = g_inputSlots[0];
        indices = g_indexBufferView;
        memcpy(vs, g_vertexShaderConstants, sizeof(vs));
        memcpy(ps, g_pixelShaderConstants, sizeof(ps));
    }

    void apply() const
    {
        g_pipelineState = pipeline;
        g_sharedConstants = shared;
        g_vertexBufferViews[0] = vertex;
        g_inputSlots[0] = slot;
        g_indexBufferView = indices;
        memcpy(g_vertexShaderConstants, vs, sizeof(vs));
        memcpy(g_pixelShaderConstants, ps, sizeof(ps));
        g_dirtyStates.vertexShaderConstants = g_dirtyStates.pixelShaderConstants = true;
        g_dirtyStates.pipelineState = g_dirtyStates.sharedConstants = g_dirtyStates.indices = true;
        g_dirtyStates.vertexStreamFirst = 0;
    }
};

#include "dragoon_lava.inl"

static constexpr unsigned playerStrips[] = {329,327,2824,2101,6550,372,747,552,6986,5246,1484,1501};
static PlayerDraw playerDraws[std::size(playerStrips)];
static unsigned playerFrame = ~0u, playerMask = 0;
static bool suppliedPlayer = false, shieldPackets = false;

static void clearPlayerDraws()
{
    for (auto &p : playerDraws)
        p.count = 0;
    shieldPackets=false;
    Egg::lavaSurface.size = 0;
    playerFrame = ~0u;
    playerMask = 0;
    suppliedPlayer = false;
}

void ForgetPlayerResource(GuestResource *r)
{
    auto &lava = Egg::lavaSurface;
    if (!r || (!fighting && !shieldPackets && !PhoenixArcade::holdResults && !lava.size))
        return;
    auto referenced = [&](const PlayerDraw &p) {
        if (!p.count) return false;
        if (r->type == ResourceType::VertexBuffer || r->type == ResourceType::IndexBuffer)
        {
            auto buffer = static_cast<GuestBuffer *>(r)->buffer.get();
            return buffer == p.vertex.buffer.ref || buffer == p.indices.buffer.ref;
        }
        if (r->type == ResourceType::Texture)
        {
            auto index = static_cast<GuestTexture *>(r)->descriptorIndex;
            for (unsigned tex : p.shared.texture2DIndices)
                if (index && tex == index) return true;
            return false;
        }
        return r == p.pipeline.vertexShader || r == p.pipeline.pixelShader ||
               r == p.pipeline.vertexDeclaration;
    };
    if (lava.size <= lava.sections.size())
        for (unsigned i = 0; i < lava.size; ++i)
            if (referenced(lava.sections[i].draw)) lava.size = 0;
    if (fighting || shieldPackets || PhoenixArcade::holdResults)
        for (const auto &p : playerDraws)
            if (referenced(p)) return clearPlayerDraws();
}

bool MaintainPlayer(const RenderCommand &command)
{
    if (Egg::active || (DragoonRoute::selected && TitanOnResults()))
        Egg::lavaSurface.capture(command);
    const bool phoenix=PhoenixArcade::visible() && PhoenixArcade::ready;
    const bool shield = !live && !phoenix && shieldFrames && !App::s_isLoading &&
        !DragoonRoute::selected && !PhoenixRoute::selected && !TitanOnResults();
    if (shieldPackets && !live && !shield)
        clearPlayerDraws();
    if ((!live && !phoenix && !shield) || !current || !current->ready || failed ||
        (PhoenixArcade::holdResults && !TitanOnResults()))
        return false;
    const auto &args = command.drawIndexedPrimitive;
    unsigned count = args.primCount;
    auto part = std::find(std::begin(playerStrips), std::end(playerStrips), count);
    if (count != 1684 && part == std::end(playerStrips))
        return false;
    auto get = [](int n) { return std::bit_cast<float>(ByteSwap32(g_vertexShaderConstants[n])); };
    if (fabsf(get(11) + 1) > .001f || fabsf(get(15)) > .001f || get(5) < .5f || get(5) > 5.f)
        return false;
    // During the shield only remember the native player commands. Never
    // replay a packet or change the native depth pass until the duel starts.
    if (shield && (count==1684 || !g_pipelineState.colorWriteEnable))
        return false;
    if (playerFrame != current->serial)
    {
        playerFrame = current->serial;
        playerMask = 0;
        suppliedPlayer = false;
    }
    if (count != 1684)
    {
        V actor = v(get(44),get(45),get(46)), camera = v(get(712),get(713),get(714));
        if (get(45) < 0)
            return false;
        // During the title the guest still submits the complete skin at
        // its entrance anchor, 1300 units beyond the flyover camera. The
        // terrain strips sharing count 327 have other roots. Keep the
        // distance check for those and for every normal in-flight pose.
        const bool staged = Egg::active && fabsf(get(45)-329.5f)<.1f && fabsf(get(46)-1500.f)<.1f;
        if (phoenix && (!PhoenixArcade::stageTarget() || !g_pipelineState.colorWriteEnable))
            return false;
        if (!staged && length3(actor - camera) > 95.f)
        {
            // The shield camera stays far from Sonic during the Phoenix intro.
            // His 329 strip leads the color pass. Require its exact world
            // origin on the other strips, since terrain also uses count 327.
            if (!phoenix || PhoenixArcade::holdResults)
                return false;
            if (part != std::begin(playerStrips) &&
                (!(playerMask & 1u) || std::memcmp(playerDraws[0].vs + 44, g_vertexShaderConstants + 44,
                                                  3 * sizeof(uint32_t)) != 0))
                return false;
        }
        if (Egg::active)
        {
            if (!Egg::stageTarget() || !g_pipelineState.colorWriteEnable) return false;
            if (count==2824 && current->sonic.inv.size()>2)
            {
                M view{};
                for (int i=0;i<4;++i)
                    view.r[i]=XMVectorSet(get(16+4*i),get(17+4*i),get(18+4*i),get(19+4*i));
                auto bindPose=[&](Rig &rig,auto &joints,bool) {
                    locateEmitter(rig,joints,XMVector3TransformCoord(actor,view),view,get);
                };
                switch(count)
                {
#include "titan_parts.h"
                }
            }
            SetPrimitiveType(args.primitiveType);
        }
        if (shield)
        {
            if (part==std::begin(playerStrips))
            {
                playerMask=0;
                suppliedPlayer=false;
            }
            else if (!(playerMask & 1u) ||
                     std::memcmp(playerDraws[0].vs+44,g_vertexShaderConstants+44,3*sizeof(uint32_t)))
                return false;
            shieldPackets=true;
        }
        if (suppliedPlayer)
            return true;
        auto i = part - std::begin(playerStrips);
        playerMask |= 1u << i;
        auto &p = playerDraws[i];
        if (phoenix)
            SetPrimitiveType(args.primitiveType);
        p.capture();
        p.count = count;
        p.start = args.startIndex;
        p.base = args.baseVertexIndex;
        return false;
    }
    if (phoenix || Egg::active) return false;
    // The face is drawn in the same pass, just after the player. Stay on the
    // guest framebuffer and depth target. Never draw a second copy.
    if (fabsf(get(46) + 1000.f) > 2.f || playerMask || suppliedPlayer || !prepared)
        return false;
    for (auto &p : playerDraws)
        if (!p.count || !p.vertex.buffer.ref || !p.indices.buffer.ref ||
            p.pipeline.renderTargetFormat != g_pipelineState.renderTargetFormat ||
            p.pipeline.depthStencilFormat != g_pipelineState.depthStencilFormat ||
            p.pipeline.sampleCount != g_pipelineState.sampleCount)
            return false;

    PlayerDraw savedState;
    savedState.capture();
    for (auto &p : playerDraws)
    {
        p.apply();
        if (!Bind(p.count))
        {
            FlushRenderStateForRenderThread();
            DrawActorStrip(p.count, p.start, p.base);
            Restore();
        }
    }
    savedState.apply();
    suppliedPlayer = true;
    return false;
}

