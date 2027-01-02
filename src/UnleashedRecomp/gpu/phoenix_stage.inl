// Submission runs on the video thread at the end of the guest's perspective
// pass. The following guest resolve, exposure, bloom, pause and CSD passes see
// these objects as part of the same scene and share its depth buffer.
namespace PhoenixArcade
{
using Mode = Phoenix::Mode;
struct Pipelines
{
    unique_ptr<RenderPipeline> solid, alpha, additive, boost, echo, caster;
    unique_ptr<RenderPipeline> titleAlpha, titleGlow;
    void create(bool reverseDepth)
    {
        auto vs = make_phoenix_vs(), ps = make_phoenix_ps();
        RenderInputElement elements[] = {{"POSITION", 0, 0, RenderFormat::R32G32B32_FLOAT, 0, 0},
                                         {"NORMAL", 0, 1, RenderFormat::R32G32B32_FLOAT, 0, 12},
                                         {"TEXCOORD", 0, 2, RenderFormat::R32G32_FLOAT, 0, 24},
                                         {"BLENDINDICES", 0, 3, RenderFormat::R32G32B32A32_FLOAT, 0, 32},
                                         {"BLENDWEIGHT", 0, 4, RenderFormat::R32G32B32A32_FLOAT, 0, 48}};
        RenderInputSlot slot(0, sizeof(Vertex));
        RenderGraphicsPipelineDesc desc;
        desc.pipelineLayout = g_pipelineLayout.get();
        desc.vertexShader = vs.get();
        desc.pixelShader = ps.get();
        desc.inputElements = elements;
        desc.inputElementsCount = std::size(elements);
        desc.inputSlots = &slot;
        desc.inputSlotsCount = 1;
        desc.renderTargetFormat[0] = g_renderTarget->format;
        desc.renderTargetCount = 1;
        desc.depthTargetFormat = g_depthStencil->format;
        desc.multisampling.sampleCount = g_renderTarget->sampleCount;
        desc.depthFunction = reverseDepth ? RenderComparisonFunction::GREATER_EQUAL
                                          : RenderComparisonFunction::LESS_EQUAL;
        desc.depthEnabled = desc.depthWriteEnabled = desc.depthClipEnabled = true;
        desc.cullMode = RenderCullMode::NONE;
        auto shadowVS = make_phoenix_shadow_vs(), shadowPS = make_phoenix_shadow_ps();
        auto shadow = desc;
        shadow.vertexShader = shadowVS.get();
        shadow.pixelShader = shadowPS.get();
        shadow.renderTargetFormat[0] = RenderFormat::R32_FLOAT;
        shadow.depthTargetFormat = RenderFormat::D32_FLOAT;
        shadow.depthFunction = RenderComparisonFunction::LESS_EQUAL;
        shadow.multisampling = {};
        caster = g_device->createGraphicsPipeline(shadow);
        solid = g_device->createGraphicsPipeline(desc);
        desc.depthWriteEnabled = false;
        desc.renderTargetBlend[0] = RenderBlendDesc::AlphaBlend();
        alpha = g_device->createGraphicsPipeline(desc);
        desc.renderTargetBlend[0].dstBlend = RenderBlend::ONE;
        additive = g_device->createGraphicsPipeline(desc);
        // Use the original animated CSD material, but target the resolved
        // display colour only. The stage can have a different format and MSAA.
        auto title = desc;
        title.renderTargetFormat[0] = BACKBUFFER_FORMAT;
        title.depthEnabled = title.depthWriteEnabled = false;
        title.depthTargetFormat = RenderFormat::UNKNOWN;
        title.multisampling = {};
        titleGlow = g_device->createGraphicsPipeline(title);
        title.renderTargetBlend[0] = RenderBlendDesc::AlphaBlend();
        titleAlpha = g_device->createGraphicsPipeline(title);
        auto titanVS = make_titan_vs(), titanPS = make_titan_ps();
        desc.vertexShader = titanVS.get();
        desc.pixelShader = titanPS.get();
        boost = g_device->createGraphicsPipeline(desc);
        desc.renderTargetBlend[0] = RenderBlendDesc::AlphaBlend();
        echo = g_device->createGraphicsPipeline(desc);
        if (!caster || !solid || !alpha || !additive || !titleAlpha || !titleGlow || !boost || !echo)
            throw runtime_error("Phoenix scene pipeline creation failed");
    }
    RenderPipeline *get(Mode mode)
    {
        return mode == Mode::Glow ? additive.get() : mode == Mode::Alpha ? alpha.get() : solid.get();
    }
};
// Fixed light sources in the original Chun-Nan coordinates. Store the
// irradiance on the existing terrain stream once instead of evaluating
// each lantern, torch and wall light at every shaded pixel.
static Phoenix::Vec fixtureLighting(Phoenix::Vec world, Phoenix::Vec n, const Phoenix::Data &data)
{
    using namespace Phoenix;
    Vec p{world.x / 2.6f, world.y / 1.5f + .34821f, world.z / 2.6f};
    Vec sum{};
    auto add = [&](Vec delta, Vec rgb, float start, float end) {
        const float d2 = dot(delta,delta);
        if (d2 >= end * end)
            return;
        const float d = std::sqrt(std::max(.0001f,d2));
        float diffuse = std::max(0.f,dot(n,delta) / d);
        sum += rgb * (diffuse * (1 - Phoenix::ease((d - start)/(end - start))));
    };
    // Direct01 is still shaded per pixel. These are the nine rt_*.light
    // records, including the red lamps at the three courtyard entrances.
    add(Vec{.350459f,12.699223f,.539982f} - p,{.905882f,.866667f,.647059f},7,15);
    add(Vec{-15.531066f,5.048955f,24.362944f} - p,{.772549f,.231373f,.086275f},4,7);
    const Vec red{.927059f,.277647f,.103529f};
    for (Vec at : {Vec{31.574875f,6.380810f,-.280479f}, Vec{-.032719f,6.380810f,-34.668011f},
                   Vec{-32.446846f,6.380810f,4.853845f}})
        add(at - p,red,3,15);
    for (Vec at : {Vec{16.359051f,6.769674f,9.931772f}, Vec{-15.836266f,7.225438f,10.672721f},
                   Vec{.527201f,9.041830f,-19.183315f}})
        add(at - p,{.584706f,.581961f,.263529f},2,5);
    add(Vec{-99.416618f,18.01437f,-23.086714f} - p,{1.54f,.846667f,.193333f},1,10);
    // Exterior lantern clusters at the cliff and gate. Their paper surfaces
    // have their own authored illumination masks in the texture bank.
    for (Vec at : {Vec{-96.04f,21.28f,-15.14f},Vec{-91.52f,21.28f,-19.28f},
                   Vec{-91.18f,21.22f,-26.51f},Vec{-95.32f,21.22f,-31.02f},
                   Vec{85.83f,40.4f,-13.16f},Vec{59.78f,40.4f,-55.95f}})
        add(at - p,red,1,at.x > 0 ? 13.f : 6.f);
    for (auto at : data.torches)
        add(at + Vec{0,1.6f,0} - world,{2.25f,.68f,.125f},2,16);
    return sum;
}

struct Landscape
{
    struct Strip
    {
        const Phoenix::Part *source;
        RenderVertexBufferView vertices;
        RenderIndexBufferView indices;
        bool sky;
        V center, extent;
        bool moonCaster;
        // A camera rejection cannot discard a caster. Test each perspective
        // independently and retain the entire strip on any intersection.
        bool inView(const V (&planes)[6]) const
        {
            for (auto plane : planes)
                if (XMVectorGetX(XMVector4Dot(plane, center)) + dot3(XMVectorAbs(plane), extent) < 0)
                    return false;
            return true;
        }
        bool inFlame(V source) const
        {
            // Same .33 focal scale and .5..96 range as shadowClip().
            V delta = source - center;
            const float depth = XMVectorGetY(delta), reach = XMVectorGetY(extent);
            if (depth + reach < .5f || depth - reach > 96.f)
                return false;
            V nearSide = XMVectorAbs(delta) - extent;
            return .33f * max(XMVectorGetX(nearSide), XMVectorGetZ(nearSide)) <= depth + reach;
        }
    };
    unique_ptr<RenderBuffer> buffer;
    vector<Strip> strips;
    void build(Phoenix::Data &data, const string &prefix = {})
    {
        size_t size = 0;
        for (auto key : {prefix + "sky", prefix + "arena"})
            for (auto &part : data.meshes.at(key))
                size += part.vertices.size() * sizeof(Vertex) + part.indices.size() * 2 + 16;
        // The main view and both lights reuse the same stream every frame.
        // Copy it to local memory once instead of repeatedly fetching upload
        // pages across PCIe. Retire staging with the frame's existing fence.
        auto staging = g_device->createBuffer(RenderBufferDesc::UploadBuffer(size));
        buffer = g_device->createBuffer(
            RenderBufferDesc::VertexBuffer(size, RenderHeapType::DEFAULT, RenderBufferFlag::INDEX));
        if (!buffer || !staging)
            throw runtime_error("Phoenix terrain allocation failed");
        auto ptr = static_cast<uint8_t *>(staging->map());
        // Fixed moon frustum from phoenix.hlsl. Only the fire frustum moves.
        const bool city = prefix=="ny/" || prefix=="dg/";
        const V moon = prefix.empty() ? v(-.674062f, .728823f, .120234f) :
            XMVector3Normalize((prefix=="ap/" || prefix=="ny/") ? (city ? v(-.694f,.504f,-.514f) : v(-.2299f,.9729f,.022f)) :
                               (city ? v(-.33435366f,.88599223f,.32128704f) : v(-.517f,.808f,.282f)));
        const V east = XMVector3Normalize(XMVector3Cross(v(0, 1, 0), moon));
        const V north = XMVector3Cross(moon, east);
        size_t offset = 0;
        for (auto key : {prefix + "sky", prefix + "arena"})
            for (auto &part : data.meshes.at(key))
            {
                const auto a = uint32_t(part.vertices.size() * sizeof(Vertex));
                const auto b = uint32_t(part.indices.size() * 2);
                auto dst = reinterpret_cast<Vertex *>(ptr + offset);
                V lo = XMVectorReplicate(1.e10f), hi = -lo;
                for (const auto &orig : part.vertices)
                {
                    auto p = orig.position, n = orig.normal;
                    V pos = vectorOf(p);
                    lo = XMVectorMin(lo, pos);
                    hi = XMVectorMax(hi, pos);
                    const auto lamps = prefix.empty() ? fixtureLighting(p,n,data) :
                        Phoenix::Vec{orig.joints[0]/127.f,orig.joints[1]/127.f,orig.joints[2]/127.f};
                    *dst++ = {{p.x, p.y, p.z},
                              {n.x, n.y, n.z},
                              {orig.u, orig.v},
                              {orig.lightU, orig.lightV, 1, 0},
                              {lamps.x, lamps.y, lamps.z, 0}};
                }
                memcpy(ptr + offset + a, part.indices.data(), b);
                const V center = XMVectorSetW((lo + hi) * .5f, 1);
                V extent = (hi - lo) * .5f + v(.05f, .05f, .05f);
                // Account for both the bob and the depression beneath a wing.
                if (Phoenix::materialPass(2, part.texture) == 14)
                    extent += v(0, 1.9f, 0);
                auto spans = [&](V axis, float halfWidth) {
                    return fabsf(dot3(center, axis)) <= halfWidth + dot3(extent, XMVectorAbs(axis));
                };
                const bool casts = spans(east, 112) && spans(north, 112) && spans(moon, 168);
                strips.push_back({&part, RenderVertexBufferView(buffer->at(offset), a),
                                  RenderIndexBufferView(buffer->at(offset + a), b, RenderFormat::R16_UINT),
                                  key.ends_with("sky"), center, extent, casts});
                offset = (offset + a + b + 15) & ~size_t(15);
                vector<Phoenix::SkinVertex>().swap(part.vertices);
                vector<uint16_t>().swap(part.indices);
            }
        staging->unmap();
        auto &cmd = g_commandLists[g_frame];
        cmd->barriers(RenderBarrierStage::COPY, RenderBufferBarrier(buffer.get(), RenderBufferAccess::WRITE));
        cmd->copyBufferRegion(buffer->at(0), staging->at(0), offset);
        cmd->barriers(RenderBarrierStage::GRAPHICS, RenderBufferBarrier(buffer.get(), RenderBufferAccess::READ));
        g_tempBuffers[g_frame].emplace_back(std::move(staging));
    }
};
// Reuse one atlas on the scene queue. Each tile has its own projection
// and a scissor to prevent long wings from crossing the atlas boundary.
struct ShadowAtlas
{
    static constexpr int tile = 1536;
    unique_ptr<RenderTexture> map, depth;
    unique_ptr<RenderFramebuffer> target;
    unsigned index = 0;
    void begin()
    {
        auto &cmd = g_commandLists[g_frame];
        if (!target)
        {
            map = g_device->createTexture(RenderTextureDesc::Texture2D(
                tile * 2, tile, 1, RenderFormat::R32_FLOAT, RenderTextureFlag::RENDER_TARGET));
            depth = g_device->createTexture(RenderTextureDesc::Texture2D(
                tile * 2, tile, 1, RenderFormat::D32_FLOAT, RenderTextureFlag::DEPTH_TARGET));
            if (!map || !depth)
                throw runtime_error("Phoenix shadow allocation failed");
            const RenderTexture *color = map.get();
            RenderFramebufferDesc fb;
            fb.colorAttachments = &color;
            fb.colorAttachmentsCount = 1;
            fb.depthAttachment = depth.get();
            target = g_device->createFramebuffer(fb);
            if (!target)
                throw runtime_error("Phoenix shadow framebuffer failed");
            index = g_textureDescriptorAllocator.allocate();
            g_textureDescriptorSet->setTexture(index, map.get(), RenderTextureLayout::SHADER_READ);
            cmd->barriers(RenderBarrierStage::GRAPHICS,
                          RenderTextureBarrier(depth.get(), RenderTextureLayout::DEPTH_WRITE));
        }
        cmd->barriers(RenderBarrierStage::GRAPHICS,
                      RenderTextureBarrier(map.get(), RenderTextureLayout::COLOR_WRITE));
        cmd->setFramebuffer(target.get());
        cmd->setViewports(RenderViewport(0, 0, tile * 2, tile));
        cmd->setScissors(RenderRect(0, 0, tile * 2, tile));
        cmd->clearColor(0, RenderColor(1, 1, 1, 1));
        cmd->clearDepth(true, 1.f);
    }
    void end()
    {
        auto &cmd = g_commandLists[g_frame];
        cmd->setFramebuffer(g_framebuffer);
        cmd->barriers(RenderBarrierStage::GRAPHICS,
                      RenderTextureBarrier(map.get(), RenderTextureLayout::SHADER_READ));
        g_dirtyStates.viewport = g_dirtyStates.scissorRect = true;
        FlushViewport();
    }
};
struct Geometry
{
    RenderVertexBufferView vb{};
    RenderIndexBufferView ib{};
};
struct Resources
{
    map<tuple<RenderFormat, RenderSampleCounts, bool>, Pipelines> pipelines;
    Landscape landscape, trials[4];
    ShadowAtlas shadows;
    GuestTexture *refraction = nullptr;
    // Allocate before the close-up, share one HDR resolve across all
    // crests, then retire it behind the normal frame fence.
    void prepareCry(bool active)
    {
        auto *target = g_renderTarget;
        if (refraction && (!active || refraction->format != target->format ||
                           refraction->width != target->width || refraction->height != target->height))
        {
            g_tempResources[g_frame].push_back(refraction);
            refraction = nullptr;
        }
        if (active && !refraction)
        {
            auto format = target->format == RenderFormat::R16G16B16A16_FLOAT
                              ? D3DFMT_A16B16G16R16F : D3DFMT_A8B8G8R8;
            refraction = CreateTexture(target->width, target->height, 1, 1, 1, format, 0, 0);
        }
    }
    bool resolveCry()
    {
        auto &cmd = g_commandLists[g_frame];
        auto *target = g_renderTarget;
        if (!target || !target->texture || target == g_backBuffer ||
            (g_backBuffer && target->texture == g_backBuffer->texture) ||
            !refraction || !refraction->texture || refraction->texture == target->texture ||
            !target->width || !target->height || target->width != refraction->width ||
            target->height != refraction->height || target->format != refraction->format)
            return false;
        const bool msaa = target->sampleCount != RenderSampleCount::COUNT_1;
        bool captured = true;
        cmd->setFramebuffer(nullptr);
        AddBarrier(target, msaa ? RenderTextureLayout::RESOLVE_SOURCE : RenderTextureLayout::COPY_SOURCE);
        AddBarrier(refraction, msaa ? RenderTextureLayout::RESOLVE_DEST : RenderTextureLayout::COPY_DEST);
        FlushBarriers();
        if (msaa)
#ifdef UNLEASHED_RECOMP_IOS
            // The scene still needs the multisample attachment after this
            // mid-frame read. A final resolve may discard the original.
            captured = cmd->resolveAndKeep(refraction->texture, target->texture);
#else
            cmd->resolveTexture(refraction->texture, target->texture);
#endif
        else
            cmd->copyTextureRegion(RenderTextureCopyLocation::Subresource(refraction->texture, 0),
                                   RenderTextureCopyLocation::Subresource(target->texture, 0));
        AddBarrier(refraction, RenderTextureLayout::SHADER_READ);
        AddBarrier(target, RenderTextureLayout::COLOR_WRITE);
        FlushBarriers();
        cmd->setFramebuffer(g_framebuffer);
        g_dirtyStates.viewport = g_dirtyStates.scissorRect = true;
        FlushViewport();
        return captured;
    }
    size_t uploadFrame = NUM_FRAMES;
    vector<Geometry> batches, actor;
    struct TitleLayer
    {
        Geometry mesh;
        UploadAllocation constants;
        RenderPipeline *pipeline;
    };
    vector<TitleLayer> title;
    bool clipTitle = false;
    map<S, unsigned> textures;
    float texture(const S &name) const
    {
        return name.empty() ? 0.f : float(textures.at(name));
    }
};
static Resources *resources = nullptr;

static bool stageTarget()
{
    if (!g_renderTarget || !g_renderTarget->texture || !g_depthStencil || !g_depthStencil->texture ||
        g_renderTarget == g_backBuffer || (g_backBuffer && g_renderTarget->texture == g_backBuffer->texture))
        return false;
    // The host draws the same perspective scene into a quarter-size
    // effects target first. That pass must not consume the one world
    // submission for this frame, even when both targets use the same format.
    const auto fullHeight = std::round(Video::s_viewportHeight * float(Config::ResolutionScale));
    if (fullHeight > 0 && g_renderTarget->height < fullHeight * .75f)
        return false;
    auto format = g_renderTarget->format;
    return (format == RenderFormat::R16G16B16A16_FLOAT || format == RenderFormat::R8G8B8A8_UNORM) &&
           g_depthStencil->format == RenderFormat::D32_FLOAT &&
           g_depthStencil->sampleCount == g_renderTarget->sampleCount &&
           g_depthStencil->width == g_renderTarget->width &&
           g_depthStencil->height == g_renderTarget->height && g_viewport.width > g_viewport.height &&
           g_viewport.height > 0;
}
static void prepareAssets()
{
    if (!active || !current || ready || renderError || !g_swapChainValid)
        return;
    try
    {
        if (!current->ready)
            current->init();
        if (!resources)
            resources = new Resources;
        // BeginArcadeStage runs after the fence for g_frame has retired.
        // Keep the opening under the existing loading fade until the upload
        // slot comes around again. Do not issue a blocking wait or re-upload.
        const auto &fight = runtime->state();
        if (fight.trial && !resources->trials[fight.trialSlot()].buffer)
            resources->uploadFrame = NUM_FRAMES;
        if (resources->uploadFrame != NUM_FRAMES)
        {
            if (resources->uploadFrame == g_frame)
                ready = true;
            return;
        }
        auto &data = runtime->data;
        if (current->sourceEffects)
            for (const auto &[key,index]:current->images)
                if(key.starts_with("source/")) resources->textures[key]=index;
        for (auto &[name, image] : data.textures)
        {
            if (image.pixels.empty()) continue;
            // Share identical resident Dark Gaia effect slots. The Phoenix
            // materials receive separate descriptors for both flame states.
            const auto key = current->images.contains(name) ? name : "phoenix/" + name;
            if (!current->images.contains(key))
                current->uploadRGBA(key, image.w, image.h, image.pixels);
            resources->textures[name] = current->images.at(key);
            vector<uint32_t>().swap(image.pixels);
        }
        if (!resources->landscape.buffer)
            resources->landscape.build(data);
        if (fight.trial && !resources->trials[fight.trialSlot()].buffer)
        {
            static constexpr const char *arena[]={"ap/","ho/","ny/","dg/"};
            resources->trials[fight.trialSlot()].build(data,arena[fight.trialSlot()]);
        }
        resources->uploadFrame = g_frame;
    }
    catch (const exception &e)
    {
        LOGFN("Phoenix material upload failed: {}", e.what());
        renderError = true;
    }
}

struct Animate
{
    Rig &rig;
    Rig &sonic;
    static Phoenix::Vec xyz(V p)
    {
        return {XMVectorGetX(p), XMVectorGetY(p), XMVectorGetZ(p)};
    }
    Phoenix::Vec joint(const char *name)
    {
        return xyz(rig.pos(name));
    }
    Phoenix::Vec bindPoint(const char *name, const Phoenix::SkinMatrix *bones, Phoenix::Vec point)
    {
        return bones[rig.id.at(name)].transform(point);
    }
    Phoenix::Vec limb(const char *name)
    {
        return xyz(sonic.pos(name));
    }
    // Only the vertical component of the guest skinning palette is
    // needed here. Quills, glove tips and soles all move during impact.
    float playerBottom(const std::vector<Phoenix::SupportPoint> &points)
    {
        XMFLOAT4 rows[256]{};
        for (int i = 0; i < sonic.N; ++i)
            XMStoreFloat4(&rows[i], XMMatrixTranspose(sonic.inv[i] * sonic.world[i]).r[1]);
        float bottom = 1.e6f;
        for (const auto &p : points)
        {
            float y = 0;
            int sum = 0;
            for (int j = 0; j < 4; ++j)
                if (int w = p.weights[j])
                {
                    const auto &row = rows[p.joints[j]];
                    y += (row.x * p.position.x + row.y * p.position.y + row.z * p.position.z + row.w) * w;
                    sum += w;
                }
            if (sum)
                bottom = std::min(bottom, y / sum);
        }
        return bottom;
    }
    void translatePlayer(Phoenix::Vec offset)
    {
        M shift = tr(vectorOf(offset));
        for (auto &joint : sonic.world)
            joint = joint * shift;
    }
    void layer(const char *name, float time, float weight, bool loop)
    {
        rig.layer(name, time, weight, loop);
    }
    void react(float frame, float weight)
    {
        // Play tired_damage through the chest and its descendants. Let the
        // hips, feet and long tail finish the current wingbeat undisturbed.
        std::array<Pose, 256> base;
        std::copy(rig.pose.begin(), rig.pose.end(), base.begin());
        rig.layer("tired_damage", frame / 30.f, weight, false);
        int spine = rig.id.at("Spine");
        for (int i = 0; i < rig.N; ++i)
            if (!rig.child(i, spine))
                rig.pose[i] = base[i];
    }
    void fatigue(const Phoenix::Hover &h)
    {
        if (h.weight <= 0)
            return;
        // Work on the posed chains before inverse-bind skinning. Rotate around
        // their joints to preserve bone lengths and carry the feather sockets.
        auto follow = [&](const char *root, const char *tip, V delta) {
            rig.bend(root, tip, rig.pos(tip) + delta, h.weight);
        };
        follow("Neck", "Head", v(h.neckSway, h.nod, 0));
        follow("Neck4", "Head", v(h.neckSway * .3f, h.nod * .46f, 0));
        follow("UpperArm_L", "FxC1_L", v(0, h.lag, 0));
        follow("UpperArm_R", "FxC1_R", v(0, -h.lag, 0));
        follow("Thight_L", "Foot_L", v(h.neckSway, 0, h.tailLift * .5f - h.lag * .18f));
        follow("Thight_R", "Foot_R", v(h.neckSway, 0, h.tailLift * .5f + h.lag * .18f));
        follow("Tail", "TailC6", v(h.tailSway, h.tailLift, 0));
    }
    // Each angle is relative to the sampled clip. Carry only the preceding
    // segment's displacement into the next pivot so bends do not accumulate
    // down a long plume. The original bone lengths and skin weights survive.
    template <class Bend> void plume(const char *root, const char *tip, Bend bend)
    {
        int first = rig.id.at(root), last = rig.id.at(tip);
        M carry = XMMatrixIdentity();
        for (int i = first; i <= last; ++i)
        {
            V pivot = rig.world[i].r[3];
            V moved = XMVector3TransformCoord(pivot, carry);
            carry = tr(-pivot) * bend(i - first) * tr(moved);
            rig.world[i] = rig.world[i] * carry;
        }
    }
    void plumage(const Phoenix::Fight &b, const Phoenix::Frame &body)
    {
        if (!b.flaming())
            return;
        using P = Phoenix::Phase;
        float weight = ease(b.airspeed / .92f);
        if (b.phase == P::Recoil)
            weight *= 1 - ease(b.frame / 14.f);
        if (weight <= 0)
            return;
        float time = b.featherPhase;
        // TailA through TailE are five distinct chains. In the stock short
        // glide their local poses are static. Delay the flight direction
        // progressively along each one, in the bird's own rolling frame.
        auto tail = [&](const char *root, const char *tip, float fan) {
            plume(root, tip, [&](int segment) {
                float w = (segment + 1) / 13.f;
                Phoenix::Vec past = b.previousHeading(segment + 1);
                float phase = time - .41f * segment - .51f * std::abs(fan);
                float lift = .085f + (.13f + .18f * w) * std::sin(phase + .21f * fan) +
                             .055f * std::sin(2 * phase - .7f * fan);
                float drift = (.046f + .095f * w) * std::sin(phase - 1.25f + .26f * fan);
                float pitch = lift - .78f * Phoenix::dot(past, body.y);
                float yaw = drift + .68f * Phoenix::dot(past, body.x);
                // Keep the low fly-through clear of the paving.
                float low = 1 - ease((b.bird.y - 6.f) / 5.f);
                pitch += low * std::max(0.f, .13f - pitch);
                return rot(pitch * weight, yaw * weight, 0);
            });
        };
        tail("TailA1", "TailA12", -2);
        tail("TailB1", "TailB12", -1);
        tail("TailC1", "TailC13", 0);
        tail("TailD1", "TailD12", 1);
        tail("TailE1", "TailE12", 2);

        // The long breast feathers stream back in flight. The tips trail
        // the roots, then fall out of the slipstream as the wings flare.
        auto breast = [&](const char *root, const char *tip, float offset) {
            plume(root, tip, [&](int segment) {
                float wave = std::sin(time - .54f * segment + offset);
                return rot(weight * (.65f + .067f * segment + .16f * wave), weight * .11f * wave, 0);
            });
        };
        breast("ChestHairA1_L", "ChestHairA7_L", 0);
        breast("ChestHairA1_R", "ChestHairA7_R", .42f);
        breast("ChestHairB1_L", "ChestHairB7_L", .87f);
        breast("ChestHairB1_R", "ChestHairB7_R", 1.19f);

        // Flex the distal feathers in sequence from elbow to wingtip.
        // Thumb2 also carries the outer flame socket.
        auto wing = [&](float sign, std::initializer_list<const char *> tips) {
            int index = 0;
            for (auto name : tips)
            {
                float span = index++ / 7.f;
                float flutter = weight * b.wingFlex(span, sign);
                int joint = rig.id.at(name);
                V pivot = rig.world[joint].r[3];
                M flex = tr(-pivot) * rot(flutter, 0, sign * span * flutter * .68f) * tr(pivot);
                rig.world[joint] = rig.world[joint] * flex;
                if (index == 8)
                {
                    int socket = rig.id.at(sign > 0 ? "FxD1_L" : "FxD1_R");
                    rig.world[socket] = rig.world[socket] * flex;
                }
            }
        };
        wing(1, {"UpperFin2_L", "ElbowFin2_L", "ForeFin2_L", "Pinky2_L", "Ring2_L", "Middle2_L", "Index2_L",
                 "Thumb2_L"});
        wing(-1, {"UpperFin2_R", "ElbowFin2_R", "ForeFin2_R", "Pinky2_R", "Ring2_R", "Middle2_R",
                  "Index2_R", "Thumb2_R"});
    }
    void palette(Phoenix::SkinMatrix *matrices, Phoenix::Frame &body, const Phoenix::Hover &h,
                 const Phoenix::Fight &b)
    {
        // Retain the source lift, bow and rise in the opening. Keep the
        // rig hip-relative during combat so the beak meets the parry point.
        if (b.phase == Phoenix::Phase::Arrival)
        {
            rig.place("", v(), 1, XMMatrixIdentity());
            auto hip = rig.pos("Hip");
            float blend = 1 - ease((b.frame - Phoenix::Fight::IntroClip) /
                                   float(Phoenix::Fight::IntroTime - Phoenix::Fight::IntroClip));
            body.p += xyz(hip - v(0, 4.6f, 0)) * blend;
            // The centre tail sweeps down through the paving at key 43.5.
            // Carry the bow on a gentle lift without shortening the plume.
            body.p.y += 2.18f * ease((b.frame - 60.f) / 26) * (1 - ease((b.frame - 88.f) / 28));
            M center = tr(-hip);
            for (auto &bone : rig.world)
                bone = bone * center;
        }
        else
        {
            rig.finishSample();
            rig.place("Hip", v(), 1, XMMatrixIdentity());
        }
        fatigue(h);
        plumage(b, body);
        for (int i = 0; i < rig.N; ++i)
        {
            auto m = XMMatrixTranspose(rig.inv[i] * rig.world[i]);
            memcpy(&matrices[i], &m, sizeof(Phoenix::SkinMatrix));
        }
    }
};

static_assert(Phoenix::Fight::ComboEnd == Rig::ComboFrames);
static_assert(Phoenix::Fight::HurtTicks == LaunchTicks);
static_assert(Phoenix::Fight::ParryTicks == ParryTicks);
// Use the measured hip-to-head and shoulder axes of the current flight
// clip. A velocity vector alone cannot choose roll in a vertical dive.
static void nightFlightFrame(Rig &rig, V up, V right, V anchor, float weight)
{
    const V pivot = rig.pos("Hips");
    auto basis = [](V vertical, V across) {
        V y = unit(vertical);
        V z = unit(XMVector3Cross(across,y));
        return M(XMVector3Cross(y,z),y,z,XMVectorSet(0,0,0,1));
    };
    const M from = basis(rig.pos("Head")-pivot, rig.pos("UpperArm_R")-rig.pos("UpperArm_L"));
    const M to = basis(up,right);
    V q = XMQuaternionRotationMatrix(XMMatrixTranspose(from)*to);
    q = XMQuaternionSlerp(XMQuaternionIdentity(),q,weight);
    const M pose = tr(-pivot)*XMMatrixRotationQuaternion(q)*tr(mix(pivot,anchor,weight));
    for (auto &joint : rig.world) joint = joint*pose;
}

static void nightLimb(Rig &rig, S a, S middle, S end, V target, V pole, float w)
{
    V start = rig.pos(a), line = target - start;
    const float upper = length3(rig.pos(middle) - start);
    const float lower = length3(rig.pos(end) - rig.pos(middle));
    const float d = clamp(length3(line), fabsf(upper - lower) + .00001f, upper + lower - .00001f);
    const float along = (d*d + upper*upper - lower*lower) / (2*d);
    const V dir = unit(line);
    const V bend = unit(pole - dir * dot3(pole,dir));
    const V mid = start + dir * along + bend * sqrtf(max(0.f,upper*upper - along*along));
    rig.bend(a, middle, mid, w);
    rig.bend(middle, end, start + dir*d, w);
}

// Drive the right fist through the chest along the same vertical line
// as the body. The other elbow stays out with its glove tucked in.
static void nightHammer(Rig &rig, const Phoenix::Fight &b)
{
    float t = float(b.finishAge());
    float w = ease((t+28)/11)*(1-ease((t-4)/14));
    if (w <= 0) return;
    // Load the shoulder before contact, give at the elbow on the
    // catch, then twist through the hit while the feet trail the hips.
    const float wind=ease((t+25)/9)*(1-ease((t+16)/5));
    const float catchHit=ease((t+13)/4)*(1-ease((t+9)/5));
    const float push=ease((t+10)/9)*(1-ease((t-2)/11));
    const float twist=.655f+.38f*wind-.29f*push+.09f*catchHit;
    const V right=vectorOf(b.side)*std::cos(twist)-vectorOf(b.axis)*std::sin(twist);
    const V forward=vectorOf(b.side)*std::sin(twist)+vectorOf(b.axis)*std::cos(twist);
    const V down = v(0,-1,0);
    const float recoil=ease((t-1)/7)*(1-ease((t-8)/10));
    const V line = unit(down+forward*(.12f+.24f*wind-.19f*catchHit+.22f*push+.49f*recoil)
                        + right*(.23f*wind-.16f*push));
    nightFlightFrame(rig,line,right,vectorOf(b.sonic),w);
    // Raise the chin in Sonic's local frame. The binding pose faces +Z.
    // Leave the chest and punching shoulder on the vertical attack line.
    int head = rig.id.at("Head");
    V pivot = rig.pos("Head");
    V sight = unit(XMVector3TransformNormal(v(0,0,1),rig.inv[head]*rig.world[head]));
    V target = unit(down + forward*(.25f+.14f*wind+.1f*catchHit));
    M gaze = tr(-pivot)*aim(sight,target,w)*tr(pivot);
    for (int i=0; i<rig.N; ++i)
        if (rig.child(i,head)) rig.world[i] = rig.world[i]*gaze;
    const V shoulder = rig.pos("UpperArm_R");
    // The muzzle is wider than the shoulders. Open the elbow out and
    // protract the punching shoulder before extending the forearm.
    const float fold = wind*.65f + catchHit*.54f + recoil*.57f;
    const V strike = unit(line*(1-.73f*fold)+forward*(.98f-.14f*push)+right*(.54f+.65f*fold));
    rig.bend("UpperArm_R","ForeArm_R",shoulder+strike,w,1+.66f*w*(1-fold));
    rig.bend("ForeArm_R","Hand_R",rig.pos("ForeArm_R")+line+forward*.35f-right*fold*.74f,w,1+.47f*w*(1-fold));
    rig.bend("Hand_R","Middle1_R",rig.pos("Hand_R")+line,w);
    // Fold the off hand over the outside of the rib cage. The cuff is
    // large, so its centre needs to clear the skin before the hand turns.
    V front = unit(forward-line*dot3(line,forward));
    // Protract the free shoulder slightly, allowing the elbow to stay
    // bent without jamming the rolled cuff between the chin and ribs.
    int arm=rig.id.at("UpperArm_L");
    for (int j=0;j<rig.N;++j)
        if (rig.child(j,arm)) rig.world[j].r[3] += front*(.16f*w);
    V guard = rig.pos("Spine1") - right*(.415f+.12f*wind) + front*(.46f+.08f*push) - line*(.06f+.14f*catchHit);
    nightLimb(rig,"UpperArm_L","ForeArm_L","Hand_L",guard,-right-line*.9f+front*.38f,w);
    rig.bend("Hand_L","Middle1_L",rig.pos("Hand_L")+right+front*.20f-line*.08f,w);
    for (int i = 0; i < 2; ++i)
    {
        S suffix = i ? "_R" : "_L";
        float lag=ease((t+14-i*2)/6)*(1-ease((t+7-i*2)/8));
        float tuck=(i ? .11f+.44f*wind+.22f*push : .24f+.78f*lag+.34f*recoil);
        V trail = -line + right*((i ? 1.f : -1.f)*(.15f+.15f*lag));
        rig.bend("Thigh"+suffix,"Calf"+suffix,rig.pos("Thigh"+suffix)+trail+forward*tuck,w);
        rig.bend("Calf"+suffix,"Foot"+suffix,rig.pos("Calf"+suffix)+trail-forward*(tuck+.26f*lag),w);
    }
}

static void nightDescent(Rig &rig, const Phoenix::Fight &b)
{
    using Fight = Phoenix::Fight;
    float t = float(b.frame);
    float dt = t-Fight::Touchdown;
    float amount = 1-ease((dt+6)/5);
    if (amount <= 0) return;
    // Carry the lateral axis through the crest like Frame::turn on the
    // Phoenix. Half a roll puts the quills back towards the chase lens.
    const V wing = vectorOf(b.side);
    float arc = Phoenix::sat((t-Fight::Crest+12)/24);
    V line = vectorOf(b.returnDirection(b.frame));
    V lateral = unit(wing-line*dot3(line,wing));
    float bank = XM_PI*ease(arc);
    V right = lateral*std::cos(bank) + XMVector3Cross(line,lateral)*std::sin(bank);
    nightFlightFrame(rig,line,right,vectorOf(b.sonic),amount);
    float streamline = amount*(1-ease((dt+13)/8));
    for (int i=0; i<2; ++i)
    {
        S side = i ? "_R" : "_L";
        V spread = right * (i ? 1.f : -1.f);
        rig.bend("Thigh"+side,"Foot"+side,rig.pos("Thigh"+side)-line+spread*.14f,streamline);
        float sweep = .42f+.83f*std::sin(XM_PI*arc);
        rig.bend("UpperArm"+side,"Hand"+side,rig.pos("UpperArm"+side)-line+spread*sweep,streamline);
    }
}

// Correct the two soles and the striking glove independently against
// the floe. The last whole-body check also covers quills, cuffs and knee.
static float nightContact(Animate &anim, const Phoenix::Fight &b, const Phoenix::Data &data,
                          const Phoenix::NightFloor &floor)
{
    const int t = b.frame - Phoenix::Fight::Touchdown;
    if (t < -5 || t > 64) return 0;
    auto &rig = anim.sonic;
    const float surface = max(floor.height(b.sonic),floor.objects.surfaceTop(b.sonic,1.15f,12.f)) + .002f;
    float weight = ease(t+1.f) * (1-ease((t-24.f)/15));
    float seat = 0;
    if (weight>0)
    {
        const int joints[] = {rig.id.at("Foot_L"),rig.id.at("Foot_R"),rig.id.at("Hand_R"),rig.id.at("Thigh_R")};
        int group[256]{};
        XMFLOAT4 rows[256]{};
        for (int i=0; i<rig.N; ++i)
        {
            // Classify the boot before the overlapping thigh branch.
            for (int k=0; k<4; ++k)
                if (rig.child(i,joints[k])) { group[i]=k+1; break; }
            XMStoreFloat4(&rows[i], XMMatrixTranspose(rig.inv[i]*rig.world[i]).r[1]);
        }
        float low[5] = {0,100,100,100,100};
        for (const auto &p : data.support)
        {
            int part = group[p.joints[std::max_element(p.weights,p.weights+4)-p.weights]];
            if (!part) continue;
            float y=0;
            int sum=0;
            for (int j=0;j<4;++j) if (int w=p.weights[j])
            {
                const auto &m=rows[p.joints[j]];
                y += (m.x*p.position.x + m.y*p.position.y + m.z*p.position.z + m.w)*w;
                sum += w;
            }
            if (sum) low[part] = min(low[part], y/sum);
        }
        // Let the bend in the rear knee carry the body's weight. Align
        // the rigid shoes and fist independently so their tips stay planted.
        seat = clamp(surface-low[4],-.08f,.08f)*weight;
        anim.translatePlayer(Phoenix::Y*seat);
        for (int i=0; i<rig.N; ++i)
        {
            int k = group[i];
            if (k && k<4)
                rig.world[i] = rig.world[i]*tr(v(0,clamp(surface-low[k]-seat,-.22f,.22f)*weight,0));
        }
    }
    float correction = max(0.f,surface-anim.playerBottom(data.support));
    anim.translatePlayer(Phoenix::Y*correction);
    return seat + correction;
}

// Pose contact in world space after the Studio scale and translation. Work on
// complete joint branches so the cuffs and glove keep the Studio pose.
static void nightLanding(Rig &rig, const Phoenix::Fight &b)
{
    const float t = float(b.frame - Phoenix::Fight::Touchdown);
    const float w = ease((t + 8) / 8) * (1 - ease((t-24)/20));
    if (w <= 0) return;
    // The punch source has a lifted hip. Remove that offset as the knee
    // touches down, then unwind the punch's shoulder twist.
    const V hips = vectorOf(b.sonic), front = vectorOf(b.axis), right = -vectorOf(b.side), up = v(0,1,0);
    const V pivot = rig.pos("Hips");
    const V shoulders = rig.pos("UpperArm_R")-rig.pos("UpperArm_L");
    M unwind = tr(-pivot)*aim(shoulders,right,w)*tr(mix(pivot,hips,w));
    for (auto &joint : rig.world) joint = joint * unwind;
    auto move = [&](float x, float y, float z) { return (right*x + up*y + front*z) * 2.44f; };
    const float settle = ease(t/15.f);
    M brace = tr(-hips) * aim(rig.pos("Spine1") - hips, move(0,.51f + .28f * settle,1), w) * tr(hips);
    for (auto &joint : rig.world) joint = joint * brace;
    rig.bend("Neck","Head",rig.pos("Neck")+move(0,1,.38f-.52f*settle),w);
    // Two-link solve with a separate pole for each elbow and knee.
    auto plant = [&](S a, S middle, S end, V target, V pole) {
        nightLimb(rig,a,middle,end,target,pole,w);
    };
    const V floor = hips - up*b.sonic.y;
    plant("Thigh_R","Calf_R","Foot_R",floor+move(.108f,.177f,-.134f),-up+right*.28f);
    plant("Thigh_L","Calf_L","Foot_L",floor+move(-.166f,.158f,.184f),front+up);
    // A toe target alone leaves roll unconstrained. Reorient the entire
    // boot using its bind frame so the standing sole stays flat on the ice.
    auto boot = [&](S name, float pitch, float yaw) {
        int id = rig.id.at(name);
        M rest = XMMatrixInverse(nullptr,rig.inv[id]);
        M now = rig.world[id];
        V p = rig.pos(name);
        rest.r[3] = now.r[3] = XMVectorSet(0,0,0,1);
        for (int k=0; k<3; ++k) now.r[k] = XMVector3Normalize(now.r[k]);
        M dq = XMMatrixTranspose(now)*rest*rot(pitch, std::atan2(b.axis.x,b.axis.z)+yaw, 0);
        auto q = XMQuaternionSlerp(XMQuaternionIdentity(),XMQuaternionRotationMatrix(dq), w);
        M align = tr(-p)*XMMatrixRotationQuaternion(q)*tr(p);
        for (int k=0; k<rig.N; ++k)
            if (rig.child(k,id)) rig.world[k] = rig.world[k]*align;
    };
    boot("Foot_L",0,.36f);
    boot("Foot_R",.14f,-1.23f);
    plant("UpperArm_R","ForeArm_R","Hand_R",floor+move(.174f,.139f,.205f),right-front*.57f);
    rig.bend("Hand_R","Middle1_R",rig.pos("Hand_R")+move(.12f,-1,.15f),w);
    // Keep the balancing elbow behind the shoulder as the torso rises.
    // Blend back to the moving wrist before releasing the elbow constraint.
    float recover = ease((t-10)/26.f);
    float follow = w*(1-ease((t-28)/14.f));
    V trailing = rig.pos("UpperArm_L") + move(-.166f+.061f*recover,-.022f-.032f*recover,-.192f+.086f*recover);
    // Maintain clearance as the large open cuff rolls past the rear boot.
    // Lower the wrist into free flight only after the hips have lifted.
    trailing=XMVectorSetY(trailing,max(XMVectorGetY(trailing),b.braceSurface+.56f));
    nightLimb(rig,"UpperArm_L","ForeArm_L","Hand_L",trailing,-right*.49f-front+up*.37f,follow);
    rig.bend("Hand_L","Middle1_L",rig.pos("Hand_L")-up*.42f-front*(1-.37f*recover),follow);
}

static M poseSonic(Rig &rig, const Phoenix::Fight &f, Battle &motion)
{
    using P = Phoenix::Phase;
    const int age = f.slamAge();
    motion.t = f.tick;
    motion.gold = f.gold;
    motion.pos = v();
    motion.lean = f.bank;
    motion.thrust = f.speed;
    motion.ascend = f.ascend;
    motion.boost = f.boostWeight;
    motion.boosting = f.boosted;
    motion.boostStart = f.boostStart;
    motion.boostEnd = f.boostEnd;
    motion.velocity = vectorOf(f.travel);
    motion.swat = f.parryAnim;
    motion.syncCombat(f);
    motion.parry = f.parry;
    motion.parried = f.parried;
    motion.swatSide = f.parrySide;
    motion.stun = f.hurt;
    if (f.phase == P::Fall)
    {
        // Keep the initial collapse. Bring the inverted portion of the
        // original clip forward in time so it resolves before contact.
        float fold = ease((f.frame - 16.f) / (Phoenix::Fight::Land - 16.f));
        motion.dead = int(f.frame + (110.f - f.frame) * fold + .5f);
    }
    else
        motion.dead = 0;
    auto dir = f.heading;
    if(f.cityTrial && f.finisher()){
        motion.boost=motion.thrust=0;
        motion.lean=motion.ascend=0;motion.poseTick=-1;motion.releaseTicks=0;
        if(f.wizard()){
            // Keep the forward flight rig through the climb and both loops.
            // A buffered melee/parry pose must never interrupt this pass.
            motion.swat=0;
            motion.boostStart=motion.boostEnd=-1;
            if(f.phase==P::Rush){
                float t=float(f.effectFrame());
                float flying=1-ease((t-Phoenix::Fight::HighEnd-1)/15.f);
                motion.thrust=flying;
                motion.boost=(.74f+.26f*ease(t/6.f))*flying;
                motion.lean=.30f*flying;
                motion.boosting=flying>.25f;
                motion.boostStart=f.tick-f.frame;
            }else if(f.phase==P::Down){
                float follow=ease((f.frame-2.f)/17)*(1-ease((f.frame-47.f)/25));
                motion.thrust=.62f*follow;
                motion.ascend=-.31f*follow;
            }
            dir=f.heading;
        }else if(!f.wizard()){
            // The stock forward boost already has a flight silhouette.
            // Blend into the ordinary breathing hover behind the Guardian.
            float dash=1.f-ease((f.guardianAge()-1.f)/15.f);
            motion.boost=motion.thrust=dash;
            motion.boostStart=motion.boostEnd=-1;
            dir=f.heading;
        }
    }
    else if (f.trial && f.finisher())
    {
        motion.thrust = motion.boost = motion.lean = motion.ascend = 0;
        motion.poseTick = -1;
        motion.releaseTicks = 0;
        if (f.trial == 1)
        {
            int a = f.finishAge();
            if (f.phase == P::Rush)
            {
                for (int beat : Phoenix::Fight::TitanBlows)
                {
                    const int dt = f.frame - beat;
                    motion.boost = max(motion.boost, ease((dt+10.f)/6) * (1-ease((dt-3.f)/6)));
                }
                motion.boost = max(motion.boost,.74f*ease((f.frame-2.f)/6));
                motion.thrust = .58f+.42f*motion.boost;
                if (a >= -14) motion.boost = 1;
            }
            if (a >= -28 && a < 19)
            {
                // Follow the authored windup, contact and follow-through.
                // Keep the fist over the chest with the arm solve below.
                motion.poseTick = clamp(int((a+26)*.35f),0,15);
                motion.releaseTicks = min(6,min(a+29,19-a));
            }
        }
        else if (f.phase == P::Rush)
            motion.thrust = motion.boost = ease((f.frame-6.f)/7);
        else
        {
            float t = float(f.frame - Phoenix::Fight::Touchdown);
            motion.thrust = motion.boost = 1 - ease((t+25)/18);
            motion.ascend = ease((t-26)/15)*(1-ease((t-69)/29));
            if (t>=-18 && t<46)
            {
                motion.poseTick = 5;
                motion.releaseTicks = min(6,min(int(t)+19,46-int(t)));
            }
        }
    }
    else if (f.finisher())
    {
        motion.boost = 1 - ease((age + 9.f) / 8);
        motion.thrust = 1 - ease((age - 3.f) / 20);
        if (age >= Phoenix::Fight::Apex - Phoenix::Fight::Slam)
        {
            // Carry the first Studio punch down through the Phoenix's back.
            // Keep the extended glove planted until the chest rebounds.
            constexpr int contact = Phoenix::Fight::Strike - Phoenix::Fight::Slam;
            motion.poseTick = age < contact ? max(0, age - contact + 5) : 5 + max(0, age - 6);
            motion.releaseTicks = clamp(min(age - contact + 6, 19 - age), 0, 6);
            if (!motion.releaseTicks)
                motion.poseTick = -1;
            dir = Phoenix::unit(Phoenix::lerp(-Phoenix::Y - f.axis * .001f, Phoenix::unit(f.bird - f.sonic),
                                              ease((age - 7.f) / 21)));
        }
    }
    if (!f.trial && f.finalRound() && f.phase == P::Down && age > 6)
    {
        // Roll out of the plunge with the shield fight's directional
        // clips. Sample the path on both sides so skipped draws and hit
        // stop cannot change the pose. The feet trail the rise and bank.
        auto travel = (f.slamHero(age + 1) - f.slamHero(age - 1)) * .5f;
        auto toward = Phoenix::unit(Phoenix::flat(f.bird - f.sonic), -f.axis);
        auto across = Phoenix::cross(toward, Phoenix::Y);
        float release = ease((age - 7.f) / 14);
        motion.thrust =
            std::lerp(motion.thrust, clamp(Phoenix::dot(travel, toward) * 4.f, -.82f, .82f), release);
        motion.lean = clamp(Phoenix::dot(travel, across) * 5.f, -.78f, .78f) * release;
        motion.ascend = clamp(travel.y * 2.2f, -.85f, .85f) * release;
        // Unfold to a loose upright hover, then tip back toward the Phoenix.
        float pitch = -XM_PIDIV2 + .001f + 1.49f * ease((age - 7.f) / 31) - .14f * ease((age - 37.f) / 26) +
                      .5f * travel.y * ease((age - 31.f) / 17);
        dir = toward * std::cos(pitch) + Phoenix::Y * std::sin(pitch);
    }
    motion.flightYaw = motion.angle = atan2f(-dir.x, -dir.z);
    motion.flightPitch = motion.pitch = atan2f(dir.y, hypotf(dir.x, dir.z));
    motion.orient();
    if (!f.finisher())
    {
        motion.flightYaw = f.flightYaw;
        motion.flightPitch = f.flightPitch;
    }
    // Briefly brace against the pressure front using the original
    // directional flight blend. This is a push, not player damage.
    if (f.phase == P::Ignite && f.stormTime() && f.frame >= Phoenix::Fight::Burst)
    {
        float t = float(f.pushAge());
        float brace = ease((t + 1) / 4) * (1 - ease((t - 6) / 16));
        motion.thrust -= .7f * brace;
        motion.pitch += .28f * brace;
    }
    M orientation = posePlayer(rig, motion);
    if (f.phase == P::Fall && f.frame > 30)
    {
        // Turn the head-first fall onto the chest. The gloves and shoes
        // carry on after the torso lands, then settle against the stone.
        float t = float(f.frame - Phoenix::Fight::Land);
        float turn = ease((t + 24.f) / 24);
        M prone = XMMatrixRotationY(-motion.angle) * rot((XM_PIDIV2 - .21f) * turn, 0, 0) *
                  XMMatrixRotationY(motion.angle);
        for (auto &joint : rig.world)
            joint = joint * prone;
        V front = vectorOf(f.axis), pivot = rig.pos("Head");
        M cheek = tr(-pivot) * XMMatrixRotationAxis(front, 1.26f * turn) * tr(pivot);
        int head = rig.id.at("Head");
        for (int j = 0; j < rig.N; ++j)
            if (rig.child(j, head))
                rig.world[j] = rig.world[j] * cheek;
        for (int i = 0; i < 2; ++i)
        {
            S suffix = i ? "_R" : "_L";
            V out = vectorOf(f.side) * (i ? -1.f : 1.f);
            float hands = ease((t + 6 - i) / 11);
            float feet = ease((t + 2 + i) / 12);
            rig.bend("UpperArm" + suffix, "Hand" + suffix,
                     rig.pos("UpperArm" + suffix) + out * .41f + front * (i ? .09f : .035f) +
                         v(0, .18f - .2865f * hands, 0),
                     turn);
            rig.bend("Thigh" + suffix, "Foot" + suffix,
                     rig.pos("Thigh" + suffix) - front * .53f + out * (i ? .12f : .18f) +
                         v(0, .19f - .408f * feet, 0),
                     turn);
            rig.bend("Foot" + suffix, "Toe" + suffix,
                     rig.pos("Foot" + suffix) - front * .15f + out * .17f + v(0, -.01f, 0), turn);
        }
    }
    // Dark Gaia is authored at 0.049 of the original model scale.
    float cinematic =
        f.finisher() ? ease((age + Phoenix::Fight::Slam) / 15.f) * (1 - ease((age - 15.f) / 43.f)) : 0;
    if (f.trial && f.finisher()) cinematic = f.phase == P::Rush ? ease(f.frame/12.f) : 1-ease(f.trialRise());
    M placement = scale((1.48f + .96f * cinematic) / .049f);
    if (f.cityTrial && !f.wizard() && f.phase == P::Rush && f.guardianAge() < 0)
        placement = placement * XMMatrixRotationAxis(vectorOf(f.axis), Phoenix::Fight::guardianMark(float(f.effectFrame())).roll);
    placement = placement * tr(vectorOf(f.sonic));
    for (auto &joint : rig.world)
        joint = joint * placement;
    if (!f.cityTrial && f.trial == 1 && (f.phase == P::Rush || f.phase == P::Down))
        nightHammer(rig,f);
    if (!f.cityTrial && f.trial == 2 && f.phase == P::Down)
    {
        nightDescent(rig,f);
        nightLanding(rig,f);
    }
    motion.pos = vectorOf(f.sonic);
    return orientation;
}

static void drawMoves(View &g, Battle &motion, const Phoenix::Fight &fight, M orientation, V eye, V forward,
                      M camera)
{
    // The game resolves the world at a different scale from the shield.
    // Pass the same projected actor size to the boost, trails and impacts.
    using P = Phoenix::Phase;
    using Fight = Phoenix::Fight;
    float cinematic = fight.finisher() ? ease((fight.slamAge() + Fight::Slam) / 15.f) *
                                             (1 - ease((fight.slamAge() - 15.f) / 43.f))
                                       : 0;
    if (fight.trial && fight.finisher()) cinematic = fight.phase == P::Rush ? ease(fight.frame/12.f) : 1-ease(fight.trialRise());
    float perspective = (1.48f + .96f * cinematic) / .049f;
    M plane = XMMatrixInverse(nullptr, camera);
    plane.r[3] = XMVectorSet(0, 0, 0, 1);
    auto &stage = *runtime;
    stage.flightDir = vectorOf(Phoenix::unit(fight.travel,fight.heading));
    stage.flightPass = !fight.finisher() && !motion.dead && !fight.hurt;
    stage.emitterSize = emitterRadius(motion.dead, .049f * perspective);
    V centerGlow = mix(g.sonic.pos("Hips"), g.sonic.pos("Spine1"), .73f);
    float dive = !fight.cityTrial && fight.trial == 1 && fight.finisher() ?
        ease((fight.finishAge()+26.f)/7) * (1-ease((fight.finishAge()-2.f)/12)) : 0.f;
    // The particle pass, cone and gold halo share the post-contact torso.
    stage.emitterChest = XMVector3TransformCoord(centerGlow, camera);
    stage.emitterSize *= 1-.19f*dive;
    if(fight.wizard() && fight.phase==P::Rush)stage.emitterSize*=.76f;
    if(fight.cityTrial && fight.trial==2 && fight.finisher()){
        float nearField=1-Phoenix::ease((Phoenix::len(stage.scene.camera.eye-fight.sonic)-3.4f)/4.f);
        stage.emitterSize*=1-.78f*nearField;
        if(fight.phase==Phoenix::Phase::Rush && fight.guardianAge()<0)
            stage.emitterSize*=.42f+.58f*nearField;
        if(fight.finisher() && fight.guardianAge()>=0 && fight.guardianAge()<Fight::GuardianReveal)
            stage.emitterSize=0.f;
    }
    drawReadyGold(g, motion, eye, forward, plane, perspective);
    if (!fight.trial && fight.phase == P::Rush && fight.frame >= Fight::PassStart)
    {
        // Bind the same boost jet and contact particles as Dark Gaia to
        // the local diagonal path. Never replay the shield's world-space path.
        int start = fight.frame - Fight::PassStart;
        motion.boostStart = fight.tick - start;
        motion.boostEnd = motion.boostStart + Fight::Climb - Fight::PassStart;
        motion.boosting = fight.frame < Fight::Climb;
        motion.velocity = vectorOf(fight.heading);
        if (fight.passHits)
        {
            int last = Fight::PassStart + (fight.passHits - 1) * Fight::PassTicks + Fight::PassTicks / 2;
            if (fight.frame - last < Fight::PassTicks)
            {
                auto &hit = motion.impacts[motion.impactCursor++];
                hit.at = vectorOf(fight.origin);
                auto dir = Phoenix::unit(fight.rushPos(last + 1) - fight.rushPos(last - 1));
                hit.dir = vectorOf(dir);
                hit.right = vectorOf(Phoenix::unit(Phoenix::cross(Phoenix::Y, dir), fight.side));
                hit.tick = fight.tick - (fight.frame - last);
                hit.kick = false;
                hit.jab = fight.passHits;
            }
        }
    }
    if (!fight.cityTrial && fight.trial && fight.phase == P::Rush)
    {
        motion.boosting = fight.boostStart > fight.boostEnd;
        motion.velocity = vectorOf(fight.heading);
    }
    else if(fight.cityTrial && fight.trial==2 && fight.phase==P::Rush){
        motion.boosting=fight.guardianAge()<0;
        if(motion.boosting){
            CrosswindPlan trail{};
            trail.flight=true;
            const float t=float(fight.effectFrame());
            for(int k=1;k<=Fight::GuardianChanges;++k){
                const float leave=float(Fight::GuardianRun[k].tick-3);
                const float elapsed=t-leave;
                if(elapsed<=0 || elapsed>=9)continue;
                const float fade=1-Phoenix::ease((elapsed-1.f)/8.f);
                const float roll=Fight::guardianMark(leave).roll-Fight::guardianMark(t).roll;
                trail.copies[trail.count++]={vectorOf(fight.impactPath(leave)), XMVectorSet(1.f,.72f,.16f,.98f*fade),roll,0};
            }
            g.renderCrosswind(trail, orientation, plane, motion.pos, eye, forward, perspective);
        }
        if(motion.boosting)motion.boostStart=fight.tick-fight.frame;
        motion.velocity=vectorOf(fight.heading);
    }
    else if(fight.wizard() && fight.phase==P::Rush){
        motion.boosting=fight.frame<Phoenix::Fight::HighEnd+13;
        motion.velocity=vectorOf(fight.heading);
    }
    if (fight.finisher())
        drawPlayerBoost(g, motion, perspective * (1-.43f*dive), eye, forward, plane, fight.cityTrial && fight.trial==2?.34f:1-.73f*dive);
    drawDamageRings(g, motion, plane.r[0], plane.r[1], forward, orientation, perspective);
    if (!fight.finisher() && (fight.pose >= 0 || fight.releaseTicks))
    {
        motion.hits.reserve(10); // Four rays per punch and two slashes.
        for (int beat = 0; beat < 3; beat++)
        {
            if (fight.trailStarts[beat] < 0)
                continue;
            int elapsed = fight.tick - fight.trailStarts[beat];
            // Use the same P22 glove lanes and S08 slash curves. Limit each
            // ray to the Phoenix contact point instead of the shield radius.
            auto first = motion.hits.size();
            motion.projectStrike(beat, 0, false);
            for (auto j = first; j < motion.hits.size(); ++j)
            {
                auto &h = motion.hits[j];
                h.age += elapsed;
                if (h.age<0 || h.age>h.length) continue;
                const unsigned key = beat==2 ? (2u+unsigned(h.jab!=0)) : unsigned(beat);
                const bool landed=h.age>=h.impact && (fight.landedBeats & (1u<<key));
                auto probe=h.probe();
                for (size_t k=stage.scene.bossFirst;k<stage.scene.bossEnd;++k)
                {
                    const auto &mesh=stage.scene.commands[k];
                    probe.sample(mesh.vertices,mesh.indices);
                }
                if (!h.fitSurface(probe,.074f*perspective,landed)) continue;
                if (landed)
                {
                    h.landed = true;
                    h.connectedAt = h.impact;
                    if (!h.jab || (h.kick && h.jab == 1))
                    {
                        auto &hit = motion.impacts[motion.impactCursor++];
                        hit.at = h.surface;
                        hit.dir = h.dir;
                        hit.right = h.across;
                        hit.tick = fight.tick - h.age + h.impact;
                        hit.kick = h.kick;
                        hit.jab = h.jab;
                    }
                }
            }
        }
        erase_if(motion.hits, [](const Hit &h) { return h.age > h.length; });
        const V center = playerCenter(motion, perspective);
        if (activeStroke(motion) && !g.sonic.authored.empty())
        {
            stage.strokeTick = motion.poseTick;
            stage.strokeCenter = center;
            stage.strokeOrientation = orientation;
            stage.strokeScale = perspective;
        }
        g.renderCrosswind(planCrosswind(motion), orientation, plane, center, eye, forward, perspective);
    }
    drawImpacts(g, motion, eye, forward, plane, perspective, orientation);
}

static void drawPlayer(const Phoenix::Fight &shot)
{
    PlayerDraw savedState;
    savedState.capture();
    drawingPlayer = true;
    g_dirtyStates = DirtyStates(true);
    try
    {
        for (auto &p : playerDraws)
        {
            if (!p.count || !p.vertex.buffer.ref || !p.indices.buffer.ref ||
                p.pipeline.renderTargetFormat != g_renderTarget->format ||
                p.pipeline.depthStencilFormat != g_depthStencil->format ||
                p.pipeline.sampleCount != g_renderTarget->sampleCount)
                continue;
            p.apply();
            if(shot.cityTrial && shot.trial==2 && shot.phase==Phoenix::Phase::Rush && shot.guardianAge()<0){
                    // The host lava light is biased heavily toward red. Only
                    // adjust the original matched player packets. The saved
                    // render state below owns both banks for subsequent draws.
                    auto word=[](float x){return ByteSwap32(std::bit_cast<uint32_t>(x));};
                    const float key[]={.52f,.62f,.51f},fill[]={.70f,.88f,.67f};
                    const float rim=.60f;
                    const float wrap[]={.205f,.28f,.39f};
                    for(int j=0;j<2;++j)for(int i=0;i<3;++i){
                        auto &ps=g_pixelShaderConstants[(36+j)*4+i];
                        auto &vs=g_vertexShaderConstants[(184+j)*4+i];
                        if(ps!=vs)continue;
                        float level=std::bit_cast<float>(ByteSwap32(ps));
                        if(level>=0 && level<=3)
                            ps=vs=word((j?fill:key)[i]+rim*wrap[i]*(j?1.f:.22f));
                    }
            }
            if (!Bind(p.count))
            {
                FlushRenderStateForRenderThread();
                DrawActorStrip(p.count, p.start, p.base);
                Restore();
            }
        }
    }
    catch (...)
    {
        Restore();
        drawingPlayer = false;
        savedState.apply();
        throw;
    }
    drawingPlayer = false;
    savedState.apply();
}

static void beginScene()
{
    g_dirtyStates.renderTargetAndDepthStencil = true;
    g_dirtyStates.viewport = g_dirtyStates.scissorRect = true;
    FlushSceneFramebuffer(g_renderTarget, g_depthStencil);
    auto &cmd = g_commandLists[g_frame];
    cmd->setGraphicsPipelineLayout(g_pipelineLayout.get());
    for (unsigned i = 0; i < 3; i++)
        cmd->setGraphicsDescriptorSet(g_textureDescriptorSet.get(), i);
    cmd->setGraphicsDescriptorSet(g_samplerDescriptorSet.get(), 3);
}
// The 60 Hz glare animation is uniform across the entire scene.
static float glarePulse(int tick)
{
    // em_boss_chn_glare_wait.lit-anim. The last key repeats the first.
    static constexpr float keys[] = {
        3.00000f, 2.97920f, 2.92960f, 2.87040f, 2.82080f, 2.80000f, 2.84687f, 2.95000f, 3.05312f,
        3.10000f, 3.06880f, 2.99440f, 2.90560f, 2.83120f, 2.80000f, 2.86250f, 3.00000f, 3.13750f,
        3.20000f, 3.17037f, 3.09630f, 3.00000f, 2.90370f, 2.82963f, 2.80000f, 2.81134f, 2.84074f,
        2.88125f, 2.92593f, 2.96782f, 3.00000f, 3.02585f, 3.05280f, 3.07995f, 3.10640f, 3.13125f,
        3.15360f, 3.17255f, 3.18720f, 3.19665f, 3.20000f, 3.17037f, 3.09630f, 3.00000f, 2.90370f,
        2.82963f, 2.80000f, 2.82080f, 2.87040f, 2.92960f, 2.97920f, 3.00000f, 2.97920f, 2.92960f,
        2.87040f, 2.82080f, 2.80000f, 2.83125f, 2.90000f, 2.96875f, 3.00000f
    };
    return keys[tick % (std::size(keys) - 1)];
}

struct StageFrame : Frame
{
    V heroLight, lightParams;
};
static_assert(sizeof(StageFrame) <= 256);

// Read the current native Results animation before the game resolves the
// world. Its palette is local to a practice-stage root. Rebase each joint
// on one courtyard mark, at the same 1.48 scale as the playable character.
// Both shadow views, the gold light and the visible strips use this pose.
static bool poseResults(Phoenix::Scene &scene, float seconds)
{
    // The strip with the hip joint supplies the trajectory for every pass.
    constexpr auto hipsStrip = std::find(std::begin(playerStrips), std::end(playerStrips), 2824);
    constexpr unsigned hipsMask = 1u << (hipsStrip - std::begin(playerStrips));
    if (!rankStart || playerFrame != current->serial || !(playerMask & hipsMask))
        return false;
    auto &rig = current->sonic;
    const auto &mark = scene.resultMark;
    const M world(vectorOf(mark.x), vectorOf(mark.y), vectorOf(mark.z), XMVectorSetW(vectorOf(mark.p), 1));
    const float t = Phoenix::ease((seconds - 5.83f) / .82f);
    const V head = v(.118f, .895f, .54f);
    const V sight = XMVector3TransformNormal(vectorOf(scene.camera.eye - mark.p), XMMatrixTranspose(world)) -
                    head * resultScale;
    const float yaw = atan2f(XMVectorGetX(sight), XMVectorGetZ(sight));
    const float pitch = -atan2f(XMVectorGetY(sight), std::hypot(XMVectorGetX(sight), XMVectorGetZ(sight)));
    // The native clip dips behind its origin before rebounding. Delay
    // the pose turn until the flip has cleared the paving.
    const float settle = Phoenix::ease((seconds - 6.28f) / .48f);
    const float turn = .41f * Phoenix::ease((seconds - 1.93f) / .76f);
    const M place = tr(-head) * XMMatrixRotationX((pitch - .218f) * settle) *
                    XMMatrixRotationY(turn + (yaw - .09f - turn) * t) *
                    tr(head) * scale(resultScale) * world;
    for (size_t i = 0; i < std::size(playerDraws); ++i)
    {
        if (!(playerMask & (1u << i)))
            continue;
        const auto &p = playerDraws[i];
        auto bindPose = [&](Rig &, auto &joints, bool boss) {
            if (boss) return;
            auto read = [&](int n) { return std::bit_cast<float>(ByteSwap32(p.vs[n])); };
            auto row = [&](int n) { return XMVectorSet(read(n), read(n + 1), read(n + 2), read(n + 3)); };
            int n = 28 * 4;
            for (unsigned joint : joints)
            {
                M skin = XMMatrixTranspose(M(row(n), row(n + 4), row(n + 8), XMVectorSet(0, 0, 0, 1)));
                rig.world[joint] = XMMatrixInverse(nullptr, rig.inv[joint]) * skin * place;
                n += 12;
            }
        };
        switch (p.count)
        {
#include "titan_parts.h"
        }
    }
    auto hips = Animate::xyz(rig.pos("Hips"));
    if (!resultEntered)
    {
        if (seconds < 1.7f && Phoenix::len(hips - mark.p) < 6.f)
            return false;
        resultEntered = true;
    }
    // Move the whole pose before the light, shadow, camera and particles
    // are resolved. No frame can reveal a stationary hero at mid-screen.
    const V local = XMVector3TransformCoord(rig.pos("Hips"),XMMatrixInverse(nullptr,place));
    if (XMVectorGetZ(local) < -5.5f)
    {
        const V shift = XMVector3TransformNormal(ResultsAura::entryArc(local),place);
        const M arc = tr(shift);
        for (auto &joint : rig.world) joint = joint * arc;
        hips = Animate::xyz(rig.pos("Hips"));
    }
    auto chest = Animate::xyz(rig.pos("Spine1"));
    scene.playerRoot = Phoenix::lerp(hips, chest, .73f);
    if (seconds > 4.5f && seconds < 7.2f)
    {
        // Round the bottom of the flight path in world space so the
        // camera, warm pool of light and both shadows follow the rebound.
        float gap = scene.playerRoot.y - mark.p.y;
        float rise = .5f * (1.04f - gap + sqrtf((gap - 1.04f) * (gap - 1.04f) + .065f));
        rise *= Phoenix::ease((seconds - 4.5f) / .5f) * (1 - Phoenix::ease((seconds - 6.7f) / .5f));
        M shift = tr(v(0, rise, 0));
        for (auto &joint : rig.world)
            joint = joint * shift;
        hips.y += rise;
        scene.playerRoot.y += rise;
        scene.camera.trackFlip(scene.playerRoot, mark.p, seconds);
    }
    scene.shadow(hips, 2.7f);
    return true;
}

// V05 samples the resolved backbuffer. Submit once, before CSD, with
// the exact pose retained by the MSAA stage pass. No readback or history
// of the previous rendered frame is needed, even when a draw is skipped.
static void resolveStroke()
{
    if (!runtime || runtime->strokeTick < 0 || !composited || !current ||
        !current->ready || renderError || !g_swapChainValid || !g_backBuffer)
        return;
    auto &r = *runtime;
    const int tick = std::exchange(r.strokeTick, -1);
    auto &cam = r.scene.camera;
    V eye = vectorOf(cam.eye), forward = vectorOf(cam.forward);
    AddBarrier(g_backBuffer, RenderTextureLayout::COLOR_WRITE);
    FlushBarriers();
    current->begin(eye, eye + forward, cam.fov, vectorOf(cam.up));
    auto &so = current->sonic;
    current->cover(so, current->playerMask, current->playerShape, &so.authored[(tick - 1) * so.N],
                   scale(r.strokeScale) * r.strokeOrientation * tr(r.strokeCenter));
    drawPlayerMotion(*current, tick, r.strokeCenter, eye, forward, r.strokeScale, cam.fov);
    g_dirtyStates = DirtyStates(true);
}

// The first native HUD draw owns the title. Frames without native CSD
// use the same path immediately before ImGui, never once per UI layer.
static void resolveHUD()
{
    resolveStroke();
    if (!resources || resources->title.empty() || !composited || renderError ||
        !g_swapChainValid || !g_backBuffer || !g_backBuffer->texture)
        return;
    auto &bank = *resources;
    auto &cmd = g_commandLists[g_frame];
    AddBarrier(g_backBuffer, RenderTextureLayout::COLOR_WRITE);
    FlushBarriers();
    SetFramebuffer(g_backBuffer, nullptr, true);
    cmd->setGraphicsPipelineLayout(g_pipelineLayout.get());
    for (unsigned i = 0; i < 3; ++i)
        cmd->setGraphicsDescriptorSet(g_textureDescriptorSet.get(), i);
    cmd->setGraphicsDescriptorSet(g_samplerDescriptorSet.get(), 3);
    const int w = int(g_backBuffer->width), h = int(g_backBuffer->height);
    // Confine departing highlights to the original 16:9 canvas on phones.
    const int dx = bank.clipTitle ? std::max(0, int(std::ceil((w-h*16.f/9)*.5f))) : 0;
    const int dy = bank.clipTitle ? std::max(0, int(std::ceil((h-w*9.f/16)*.5f))) : 0;
    cmd->setViewports(RenderViewport(0, 0, w, h));
    cmd->setScissors(RenderRect(dx, dy, w-dx, h-dy));
    RenderInputSlot slot(0, sizeof(Vertex));
    for (auto &layer : bank.title)
    {
        cmd->setPipeline(layer.pipeline);
        SetRootDescriptor(layer.constants, 0);
        cmd->setVertexBuffers(0, &layer.mesh.vb, 1, &slot);
        cmd->setIndexBuffer(&layer.mesh.ib);
        cmd->drawIndexedInstanced(layer.mesh.ib.size / 2, 1, 0, 0, 0);
    }
    bank.title.clear();
    g_dirtyStates = DirtyStates(true);
}

// The direction at Triangle entry defines a local stage. All cameras,
// contact points and shadow anchors turn with that same frame.
static void nightCamera(Phoenix::Scene &s, const Phoenix::Fight &b)
{
    using namespace Phoenix;
    // Rush and Down have separate phase clocks. Follow the absolute
    // impact time through the slam so the camera never replays the sweep.
    const float age = float(b.finishAge());
    const float t = b.trial == 1 ? Fight::titanTime(age + Fight::GroundSlam) : float(b.frame);
    auto p = [&](float x,float y,float z) { return b.trialPos(x,y,z); };
    auto lens = [&](float x,float y,float z) { return b.nightPos(x,y,z); };
    Vec eye, target;
    float fov = 43;
    if (b.trial == 1)
    {
        float sweep = Phoenix::ease(t/40);
        float under = Phoenix::ease((t-38)/32);
        float launch = Phoenix::ease((t-76)/31);
        float high = Phoenix::ease((t-96)/36);
        float slam = Phoenix::ease((t-103)/50);
        float settle = Phoenix::ease((age-2)/42);
        // Stay inside the buildings during the low sweep. Open the
        // lens a little to keep the approaching hero in the shot.
        eye = lerp(p(-7,8.4f,16.8f),p(-4,5.4f,16.4f),sweep);
        fov += 9*(1-sweep);
        target = lerp(p(0,7,2),p(0,5,-2),sweep);
        eye = lerp(eye,p(22,4.6f,12),under);
        target = lerp(target,p(0,9.1f,-5.2f),under);
        eye = lerp(eye,p(28,20,7),launch);
        eye += lens(-4,17,-4)*(Fight::TrialScale*high);
        target = lerp(target,p(1.9f,22.8f,-8),launch);
        target += lens(.3f,6.9f,-.5f)*(Fight::TrialScale*high);
        fov += 10*under - 8*high;
        // Profile both boost contacts before pulling out for the launch.
        float knees = Phoenix::ease((t-19)/14)*(1-Phoenix::ease((t-41)/16));
        float back = Phoenix::ease((t-56)/18)*(1-Phoenix::ease((t-79)/19));
        eye = lerp(eye,p(1,3.3f,13),knees);
        target = lerp(target,p(.4f,2.7f,-1),knees);
        eye = lerp(eye,p(12,5,-8.4f),back);
        target = lerp(target,p(0,8.25f,-6.5f),back);
        // Follow the chest all the way to contact, then let the camera
        // settle independently of the smaller bounce in the limbs.
        Vec hand = b.sonic + lens(0,-.97f-.82f*settle,.68f);
        float drive=Phoenix::ease((t-143)/41);
        float catchUp=Phoenix::ease((age+1)/13);
        // Let the pair descend through the frame. A camera bolted
        // to the knuckles cancels the acceleration of the punch.
        float lag=std::sin(Pi*drive)*2.8f+3.3f*drive*(1-catchUp);
        // Look past the shoulder from the head end. The free arm swings
        // through the sight line of the launch camera during the catch.
        Vec close = hand + lens(15.9f+4.1f*drive,9.3f+lag,-10.7f+8.2f*drive);
        target = lerp(target,hand+Y*(lag*.42f-1.3f*(1-drive)),slam);
        eye = lerp(eye,close,slam);
        target = lerp(target,p(0,5.6f,-7.4f),settle);
        eye = lerp(eye,p(14,8.6f,6.4f),settle);
        fov += 6*slam-3*settle;
    }
    else if (b.phase == Phase::Rush)
    {
        float swallow = Phoenix::ease(t/(Fight::BellyEntry + 20));
        float pan = Phoenix::ease((t-Fight::BellyEntry-12)/(Fight::InsideTicks-24));
        eye = lerp(p(12,6,22),p(6.5f,5.4f,21),swallow);
        eye += p(-12,-1.7f,-4.8f)*pan;
        target = lerp(p(0,6,5),p(0,5.8f,.8f),swallow);
        target += p(0,.36f,-1.5f)*pan;
        float swell = Phoenix::ease((age+21)/21);
        fov += 6*swell + 8*Phoenix::ease((t-7)/7)*(1-Phoenix::ease((t-Fight::BellyEntry)/10));
        eye += p(-2,-1,4)*swell;
    }
    else
    {
        // Follow from behind the quills. Stay on the same side of the
        // half-loop and let the returning hero overtake the descending lens.
        float dt = age-Fight::Touchdown;
        float ascent = Phoenix::ease((age-1)/15);
        float tip = Phoenix::ease((age-Fight::Crest+11)/25);
        float land = Phoenix::ease((dt+17)/17);
        float rise = Phoenix::ease((dt-26)/69);
        float brace = Phoenix::ease((dt-2)/20);
        // Let the bank travel across the frame. A rigid chase offset
        // cancels the visible curvature of even a wide return arc.
        float bank = Phoenix::ease((age-12)/10)*(1-Phoenix::ease((age-43)/15));
        Vec offset = lerp(lens(-4,-8,13),lens(-3.2f,8,10),tip);
        // Show the crest in profile. The pilot crosses the view just as
        // the camera turns from the rising back view into the dive.
        offset += lens(-16.f,1,-6.3f)*bank;
        Vec chase = b.sonic + offset;
        Vec drift = b.axis*((dot(b.sonic,b.axis)-b.braceRadius*.5f)*.60f*bank);
        Vec low = lens(-2.45f,1.42f+b.braceSurface,b.braceRadius+2.67f);
        eye = lerp(p(-7.5f,2.7f,20.2f),chase,ascent);
        eye = lerp(eye,b.sonic+low-b.nightExit(Fight::Touchdown),land);
        if (dt >= 0) eye = low;
        eye += lens(.26f,.09f,-.2f)*brace + lens(4.5f,7.8f,3.9f)*rise;
        if (dt>=0) eye.y += 1.8f*std::sin(Pi*rise);
        target = lerp(p(0,6.16f,-.7f),b.sonic+lens(0,.25f+.12f*land,-.12f)-drift,Phoenix::ease(age/2));
        fov = 49 + 8*Phoenix::ease(age/4) - 12*ascent + 6*tip + land*2 - brace*4 + rise*6;
    }
    float shock = age >= 0 ? 1-Phoenix::ease(age/16) : .39f*(1-Phoenix::ease((b.tick-b.staggerTick)/8.f));
    eye += lens(.34f*std::sin(2.17f*t),.62f*std::cos(2.73f*t),0)*shock;
    if (b.trial == 2 && age >= Fight::Touchdown)
    {
        // An angular kick has to move the aim point, too. Orbiting the
        // player alone kept the impact perfectly fixed at screen center.
        float d = age-Fight::Touchdown;
        float decay = (1-Phoenix::ease(d/21))*std::exp(-.095f*d);
        Vec kick = lens(.14f*std::sin(1.72f*d),-.235f*std::cos(1.43f*d),.04f*std::sin(2.27f*d))*decay;
        target += kick;
        eye = eye - kick*.56f;
        fov += 3.f*std::cos(.6f*d)*decay;
    }
    if (float u = b.trialRise(); u > 0)
    {
        // End on the same over-the-shoulder axis and lens as gameplay.
        // Clear the hero's path before he flies back to the attack lane.
        float pan = Phoenix::ease(u);
        Vec away = unit(b.sonic - b.bird,b.axis);
        Vec chase = b.sonic + away*10.2f + Y*3.5f + b.side*1.45f;
        Vec focus = lerp(b.sonic,b.bird,.48f)+Y*1.15f;
        eye = lerp(eye,chase,Phoenix::ease(std::min(1.f,u*1.33f)));
        target = lerp(target,focus,pan);
        fov = std::lerp(fov,62.f,pan);
    }
    if (b.trial==1 && s.floor)
    {
        // The last parry can leave Titan near any wall. Keep the dolly
        // on the arena side of the first facade, including the near plane.
        Vec ray=eye-target;
        float reach=std::max(.1f,len(ray));
        float fraction=s.floor->objects.contact(target,eye);
        if (fraction<=1.f)
            eye=target+ray*std::max(.04f,fraction-1.4f/reach);
    }
    s.camera.tracking = false;
    s.camera.aim(eye,target,fov);
}

static void nightEffects(Phoenix::Scene &s, const Phoenix::Fight &b)
{
    using namespace Phoenix;
    int age = b.finishAge();
    if (b.trial == 2 && age >= Fight::Touchdown && age < Fight::Touchdown + 23)
    {
        float u = (age-Fight::Touchdown)/23.f;
        float radius = .52f + 7.3f*u*(2-u);
        Vec contact = flat(b.sonic)+Y*.09f;
        s.quad(s.batch("eff_com_ray_ring05",Mode::Glow, gold.alpha(.71f*(1-u))),contact,
               {radius,0,0},{0,0,radius});
        s.glow(contact,2.4f,white.alpha(.68f*(1-Phoenix::ease(u*3))));
    }
    if (b.trial == 2 && age >= -6 && age < 33)
    {
        float t = Phoenix::sat((age+6)/39.f);
        float a = Phoenix::ease((age+6)/6.f)*(1-Phoenix::ease(t));
        Vec core = b.trialPos(0,5.5f,0);
        s.glow(core, 22+17*t, gold.alpha(.85f*a));
        s.glow(core, 29+22*t, white.alpha(.87f*a), "eff_common_cross_ray00",.23f*t);
        for (int i=0; i<32; ++i)
        {
            float angle = i*2.4f;
            Vec dir = unit(radial(angle) + Y*(.11f+1.6f*std::sin(i*7.f)));
            float span = 10+float((i*13)%21);
            auto ray = [&](float q) {return core + dir * (span*(1+q)*q) + Y*(q*6);};
            s.streak(ray(std::max(0.f,t-.21f)),ray(t),.19f*(1-t),gold.alpha(.93f*a));
            s.glow(ray(t),.54f*(1-t),white.alpha(a));
        }
    }

    if (b.phase == Phase::Rush)
    {
        // A short tail across the distance actually travelled, persisting
        // for a few frames after the body disappears inside Big Mother.
        if (b.trial == 2 && b.frame > Fight::BellyEntry-Fight::Dash && b.frame < Fight::BellyEntry+7)
        {
            float a = 1-Phoenix::ease((b.frame-Fight::BellyEntry)/7.f);
            Vec start = b.breakPos(Fight::BellyEntry-Fight::Dash);
            Vec head = b.breakPos(std::min(b.frame,Fight::BellyEntry));
            Vec tail = lerp(start,head,1-a);
            s.streak(tail,head,1.32f,gold.alpha(.89f*a));
            s.streak(tail,head,.49f,white.alpha(.97f*a));
            s.glow(head,2.1f,gold.alpha(.59f*a));
        }
        if (b.trial == 1)
        {
            float a = b.frame < 9 ? 0.f : 1.f;
            for (int i=0; i<4 && a>0; ++i)
            {
                Vec from=b.throwPos(b.frame-i-1), to=i ? b.throwPos(b.frame-i) : s.playerRoot;
                float energy = sat((len(to-from)-.87f)*.88f);
                float clear = b.frame >= Fight::TitanBlows.back()-6 && i == 0 ? .19f : .67f;
                s.streak(from,to,.57f*(1-.2f*i),gold.alpha(clear*energy));
                a = energy;
            }
        }
    }

    if (b.phase == Phase::Down && b.trial == 2 && age < Fight::Touchdown)
    {
        // One uninterrupted trail. No second flash or thrust at the crest.
        float a = 1-.33f*Phoenix::ease((age-18)/10.f)*(1-Phoenix::ease((age-36)/10.f));
        for (int i=0; i<std::min(8,age); ++i)
        {
            Vec from=b.nightExit(age-i-1), to=b.nightExit(age-i);
            s.streak(from,to,1.06f*(1-.12f*i),gold.alpha(a*.76f));
            s.streak(from,to,.46f*(1-.12f*i),white.alpha(a*.84f));
        }
    }
}

// Resolve the support of the same skinned positions that go to the
// renderer and the shadow atlas. Each boot can sit at a different height.
static float seatNightBoss(Phoenix::Scene &s, const Phoenix::Fight &b, Rig &rig, size_t first,
                           float airborne = 0.f)
{
    using namespace Phoenix;
    const bool titan = b.trial == 1;
    const bool down = b.phase == Phase::Down || b.phase == Phase::Results;
    const bool thrown = titan && b.phase == Phase::Rush && b.frame > Fight::TitanBlows[0];
    const bool leap = titan && b.phase==Phase::Orbit && b.nightMove()==Fight::NightMove::Wave &&
                      b.waveStyle()==2 && rig.clips.contains("jumpWave");
    const bool jump = b.phase==Phase::Orbit && b.nightMove()==Fight::NightMove::BodySlam;
    const float age = b.phase==Phase::Results ? 300.f : float(b.finishAge());
    const bool toppled = (down && b.trialRise() < .72f) || (!titan && b.inside() && age > -6);
    const auto &floor = *s.floor;
    const float target = down && !titan ? Phoenix::ease(age/12) : 1.f;
    const float planted = thrown ? 1-Phoenix::ease((b.frame-Fight::TitanBlows[0])/2.5f) : 1-airborne;
    const float supported = thrown ? 0.f : toppled ? target : planted;
    std::array<int,256> limb{};
    for (int i=0;i<2;++i)
    {
        S suffix = i ? "_R" : "_L";
        int foot = rig.id.at("Foot"+suffix), calf = rig.id.at("Calf"+suffix);
        for (int n=0; n<rig.N; ++n)
            if (rig.child(n,foot)) limb[n] = i+1;
            else if (rig.child(n,calf)) limb[n] = i+3;
    }
    // In the KO clips the back spikes sit below the authored floor.
    // They should compress at the floor, never prop up the torso.
    const int pelvis=rig.id.at("Hips");
    float pelvisGap=1.e5f;
    float low = 1.e5f, sole[2] = {1.e5f,1.e5f};
    for (size_t i = first; i < s.count; ++i)
    {
        const auto &q = s.commands[i];
        for (size_t j=0; j<q.vertices.size(); ++j)
        {
            Vec v = q.vertices[j].p;
            if (v.y > 11*Fight::TrialScale && !toppled && !jump) continue;
            const auto &skin = q.source->vertices[j];
            int joint=skin.joints[std::max_element(skin.weights,skin.weights+4)-skin.weights];
            const int bone=limb[joint];
            if (toppled && joint==pelvis && v.y<pelvisGap+1)
                pelvisGap=std::min(pelvisGap,v.y-floor.height(v));
            if (v.y > 1.f + low && (bone < 1 || bone > 2 || v.y > 1.f + sole[bone-1])) continue;
            float gap = v.y - floor.height(v);
            low = std::min(low,gap);
            if (bone == 1 || bone == 2) sole[bone-1] = std::min(sole[bone-1],gap);
        }
    }
    constexpr float margin = .002f;
    float root = 0, left = 0, right = 0;
    if (toppled)
    {
        const float settle=Phoenix::ease((age-(titan ? 0.f : 37.f))/(titan ? 9.f : 34.f)) *
                           (1-Phoenix::ease(b.trialRise()/.43f));
        float rest=pelvisGap < 100 ? std::min(pelvisGap+(titan ? .46f : .69f),low+2.25f) : low;
        // As soon as Titan braces, the heels support the lift. The
        // rotating shoulder spikes and the planted palm can cross the
        // floor plane and must never become the root of the character.
        float stand= titan ? Phoenix::ease(b.trialRise()/.15f)
                           : Phoenix::ease((b.trialRise()-.39f)/.33f);
        float plantedLow=std::min(sole[0],sole[1]);
        if (plantedLow>99) plantedLow=low;
        root=(margin-std::lerp(std::lerp(low,rest,settle),plantedLow,stand))*supported;
        // Let both heels settle after the body rocks back. Keep the
        // natural upturned toes and release the constraint for get-up.
        if (sole[0]<100 && sole[1]<100)
        {
            left=std::clamp(margin-sole[0]-root,-1.5f,0.f)*settle;
            right=std::clamp(margin-sole[1]-root,-1.5f,0.f)*settle;
            left+=(plantedLow-sole[0])*stand;
            right+=(plantedLow-sole[1])*stand;
        }
    }
    else if (sole[0]<100 && sole[1]<100)
    {
        float base = std::min(sole[0],sole[1]);
        // The feet in the idle and winding-up clips have different
        // authored heights. Seat both soles independently, then blend the
        // correction through the calves. A real launch bypasses both.
        float hop = !titan && b.phase == Phase::Arrival && b.frame > Fight::TrialRoar + 32 ?
                    Phoenix::ease((base-.17f)/.47f) : 0;
        float weight = planted * (1-hop);
        root = (margin-base)*weight;
        // Preserve the lifted foot during authored steps. Pulling both
        // boots down throughout a stride makes the sole skate along stone.
        float stride = titan && b.phase==Phase::Orbit ? Phoenix::ease(b.frame/18.f)*
            (1-Phoenix::ease((b.frame-b.moveLength()+18.f)/18.f)) : 0.f;
        const auto foot = [&](int k) { return -(sole[k]-base)*weight*(1-stride); };
        left = foot(0);
        right = foot(1);
    }
    if (b.phase == Phase::Arrival && b.frame < Phoenix::Fight::DropTime)
    {
        root = b.dropHeight() + margin - low;
        left = right = 0;
    }
    if (jump && b.frame>=32 && b.frame<=Fight::BodyHit+14)
    {
        // Drive the lowest part of the moving body along the launch arc.
        // At the slam the legs compress before returning to the foot solve.
        float airborne=Phoenix::ease((b.frame-32.f)/8)*(1-Phoenix::ease((b.frame-Fight::BodyHit)/14.f));
        root=std::lerp(root,margin-low,airborne)+b.bodyLift();
        left*=1-airborne;
        right*=1-airborne;
    }
    if (b.phase == Phase::Rush && b.launchLift>0 && b.frame<12)
    {
        float blend=Phoenix::ease(b.frame/12.f);
        root=std::lerp(margin-low+b.launchLift,root,blend);
        left*=blend;
        right*=blend;
    }
    if (leap && b.frame>=54 && b.frame<Fight::WaveHit)
    {
        float u=(b.frame-54.f)/(Fight::WaveHit-54);
        root+=84*u*(1-u);
        float free=Phoenix::ease(u*7)*(1-Phoenix::ease((u-.86f)*7.15f));
        left*=1-free;
        right*=1-free;
    }
    const float shifts[] = {0,left,right,left*.45f,right*.45f};
    for (size_t i=first; i<s.count; ++i)
    {
        auto &q = s.commands[i];
        for (size_t j=0; j<q.vertices.size(); ++j)
        {
            auto &p = q.vertices[j].p;
            p.y += root;
            if (left || right)
            {
                auto &skin = q.source->vertices[j];
                float delta = 0;
                int sum = 0;
                for (int k=0; k<4; ++k) if (int w=skin.weights[k])
                {
                    sum += w;
                    delta += w * shifts[limb[skin.joints[k]]];
                }
                if (sum) p.y += delta / sum;
            }
            if (p.y < .12f) p.y = std::max(p.y, floor.height(p)+margin);
        }
    }
    return root;
}

// Correct the pose against the final, ground-fitted skin, after the
// authored flight path and before projecting shadows, the jet and effects.
// Touch only the frame-local copy. A paused frame must solve identically.
static void touchTitan(Phoenix::Scene &s, Phoenix::Fight &b, size_t first, Animate &anim)
{
    using namespace Phoenix;
    using P = Phoenix::Phase;
    if (!b.finisher() || b.phase == P::Results) return;
    const int frame = Fight::GroundSlam + b.finishAge();
    const bool leg = frame == Fight::TitanBlows[0];
    const bool back = frame == Fight::TitanBlows[1];
    const bool drive = frame >= Fight::TitanBlows[2] && frame <= Fight::GroundSlam+2;
    if (!leg && !back && !drive) return;

    auto point = [&](const char *name) {
        XMFLOAT3 p;
        XMStoreFloat3(&p,anim.sonic.pos(name));
        return Vec{p.x,p.y,p.z};
    };
    Vec dir = leg ? -b.axis : back ? Y : -Y;
    Vec tip = leg ? b.sonic + Y*.23f : point(back ? "Nose" : "Middle1_R");
    tip += dir*(leg ? .41f : back ? .15f : .11f);
    // Intersect a short segment through the contact point on both sides.
    // The nearest outward face is the contact, even on a folded limb.
    float hit = 2.f;
    Vec contact = tip;
    for (size_t i = first; i < s.count; ++i)
    {
        auto &q = s.commands[i];
        const auto &ix = q.source->indices;
        for (size_t j = 0; j+2 < ix.size(); j+=3)
        {
            Vec a = q.vertices[ix[j]].p;
            Vec edge = q.vertices[ix[j+1]].p-a;
            Vec other = q.vertices[ix[j+2]].p-a;
            Vec h = cross(dir,other);
            float det = dot(edge,h);
            if (std::abs(det) < 1.e-7f) continue;
            Vec delta = tip-a;
            float u = dot(delta,h)/det;
            if (u < 0 || u > 1) continue;
            Vec k = cross(delta,edge);
            float v = dot(dir,k)/det;
            if (v < 0 || v+u > 1) continue;
            float depth = dot(other,k)/det;
            if (depth >= -1.25f && depth < hit) hit = depth;
        }
    }
    if (hit > 1.25f) return;
    contact = tip + dir*hit;
    Vec shift = dir*hit;
    if (drive && b.finishAge()>0) shift=shift*(1-Phoenix::ease(b.finishAge()/3.f));
    anim.translatePlayer(shift);
    b.sonic += shift;
    s.playerRoot = b.sonic;
    for (auto &fx : b.effects)
        if (fx.type == Effect::Hit && (fx.tick == b.tick ||
            (drive && b.tick-fx.tick == frame-Fight::TitanBlows.back())))
            fx.p = contact;
    if (drive)
    {
        nightCamera(s,b);
        float hold = 1-Phoenix::ease((b.finishAge()-1.f)/5);
        float pulse = .77f+.15f*std::cos(1.3f*frame);
        s.glow(contact,1.26f,white.alpha(.67f*hold*pulse),"eff_common_cross_ray00",frame*.21f);
        s.glow(contact,1.07f,gold.alpha(.71f*hold));
    }
}

// Use the club's wrist track in the same pose as the two arms. Re-aim
// only the end of each swing, leaving the windup and recoil authored.
static void trialClub(Phoenix::Scene &s, const Phoenix::Fight &b, Rig &rig, Phoenix::Frame body)
{
    using namespace Phoenix;
    using Move = Fight::NightMove;
    const bool broken=b.finalRound() && b.finishTime>0;
    if (!broken) s.brokenAt=-1;
    if (broken && (b.phase==Phase::Results || b.frame>=38)) return;
    const bool attack=b.phase==Phase::Orbit || b.vulnerable();
    const float since=float(b.tick-b.tiredStart);
    auto &bone = s.palette[rig.id.at("Club")];
    auto point = [&](Vec p) { return body(bone.transform(p)); };
    // The weapon track also has a translation for the old summon.
    // Take rotation from it and keep a fixed pivot inside the palm.
    Vec grip=body(Animate::xyz(XMVector3TransformCoord(v(.78f,-.03f,.09f),
                                    rig.world[rig.id.at("Hand_R")])));
    Vec y = unit(point(Y)-point({}),Y);
    Vec x = unit(point({1,0,0})-point({}));
    float t = b.motionFrame(b.vulnerable() ? b.trialContact()+since : float(b.frame));
    float weight = 0;
    Vec to = b.strikePoint();
    if (attack && b.nightMove()==Move::Triple)
    {
        for (auto hit : Fight::ClubHits)
        {
            float dt=t-hit;
            weight += Phoenix::ease((dt+5)/5)*(1-Phoenix::ease((dt-2)/10));
            if (dt>=-5 && dt<12)
            {
                // Catch the near side of the club against the guard. Turn
                // the head away from the chase lens as the parry rebounds.
                Vec away=unit(Y*.42f-cross(Y,b.look));
                float deflect=b.parried ? Phoenix::ease(dt/6)*(1-Phoenix::ease((dt-6)/6)) : 0;
                to += away*(4.55f+4.f*deflect);
            }
        }
    }
    else if (attack && b.nightMove()==Move::Wave)
    {
        const float d=t-Fight::WaveHit;
        weight=Phoenix::ease((d+3)/3)*(1-Phoenix::ease((d-11)/14));
        to=b.court+b.look*36.f+Y*3.85f;
        if (b.waveStyle()==0) to=b.court+unit(b.look+cross(Y,b.look)*.53f)*36.f+Y*3.85f;
        if (b.waveStyle()==2) weight=0;
        // Clear the player's line of sight as the club is wound up.
        if (d<-25)
        {
            weight=.54f*Phoenix::ease((b.frame-3.f)/16)*(1-Phoenix::ease((b.frame-48.f)/18));
            to=grip+Y*19.f-cross(Y,b.look)*13.f;
        }
    }
    if (weight>0)
    {
        auto turn=aim(vectorOf(y),vectorOf(unit(to-grip,y)),weight);
        y=Animate::xyz(XMVector3TransformNormal(vectorOf(y),turn));
        x=Animate::xyz(XMVector3TransformNormal(vectorOf(x),turn));
    }
    // Roll the club out beside the resting hand. At all other low
    // angles lift the head just enough to keep it out of the paving.
    const float rest=(b.phase==Phase::Down || b.phase==Phase::Results) ?
        (b.phase==Phase::Results ? 1.f : Phoenix::ease((b.frame+2.f)/10))*(1-Phoenix::ease(b.trialRise()/.63f)) : 0.f;
    if (rest>0)
    {
        Vec out=unit(flat(grip),-cross(Y,b.look));
        Vec resting=unit(out*.82f-b.look*.62f+Y*((3.94f-grip.y)/16.f));
        y=unit(lerp(y,resting,rest),resting);
    }
    // The haft also projects behind the fist. On low upward strikes,
    // let the grip slide towards the butt to keep it above the floor.
    grip.y=std::max(1.17f,grip.y);
    const float minTilt=std::clamp((4.05f-grip.y)/(grip.y<4.05f ? 5.7f : 19.48f),-1.f,.92f);
    if (y.y<minTilt)
        y=unit(flat(y),-cross(Y,b.look))*std::sqrt(1-minTilt*minTilt)+Y*minTilt;
    Vec z=unit(cross(x,y),b.look);
    x=unit(cross(y,z));
    constexpr float size=4.1f;
    float haft=std::min(1.25f*size,(grip.y-1.06f)/std::max(.01f,y.y));
    Phoenix::Frame club{x*size,y*size,z*size,grip-y*haft};
    if (broken)
    {
        // Release the grip once. Fragment the actual weapon in its last
        // world transform so no debris follows the hand or reaches Results.
        if (s.brokenAt!=b.finishTime)
        {
            s.brokenAt=b.finishTime;
            s.brokenClub=club;
        }
        const float t=float(b.frame);
        const float shrink=1-Phoenix::ease((t-16.f)/22.f);
        for (const auto &part:s.data.meshes.at("ap/weapon"))
        {
            auto &q=s.batch(part.texture,Mode::Solid,{});
            q.terrain=true;
            for (size_t i=0;i+2<part.indices.size();i+=3)
            {
                Vec center{};
                for (int j=0;j<3;++j) center+=part.vertices[part.indices[i+j]].position*(1.f/3);
                Vec pivot{(std::floor(center.x*2)+.5f)*.5f,(std::floor(center.y*2)+.5f)*.5f,
                           (std::floor(center.z*2)+.5f)*.5f};
                float a=dot(pivot,{7.31f,4.93f,11.1f});
                Vec drift=Vec{std::sin(a),0,std::cos(a)}*(t*.19f);
                Vec pos=s.brokenClub(pivot)+drift;
                pos.y=std::max(.74f*shrink,pos.y+t*(.22f+.17f*std::sin(3*a)-.023f*t));
                float spin=t*(.083f+.13f*std::sin(a));
                auto roll=[&](Vec p){ return Vec{p.x*std::cos(spin)-p.y*std::sin(spin),
                    p.y*std::cos(spin)+p.x*std::sin(spin),p.z}; };
                auto &c=s.brokenClub;
                if (q.vertices.size()>65532) break;
                for (int j=0;j<3;++j)
                {
                    const auto &src=part.vertices[part.indices[i+j]];
                    Vec pt=pos+roll(c(src.position)-c(pivot))*shrink;
                    pt.y=std::max(.01f,pt.y);
                    q.indices.push_back(uint16_t(q.vertices.size()));
                    q.vertices.push_back({pt,src.u,src.v,unit(roll(c(src.normal)-c.p))});
                }
            }
        }
        return;
    }
    s.model("ap/weapon",club,false,{},true);
    if(s.sourceEffects && attack && b.nightMove()==Move::Triple) {
        // The edge is sampled after the club pivot and ground correction.
        // A left-hand sweep never borrows the mallet trail.
        Vec end=club(Y*4.1f);
        for(int k:Fight::ClubHits) {
            float u=t-k;
            if(u< -12 || u>9) continue;
            float fade=Phoenix::ease((u+12)/7.f)*(1-Phoenix::ease((u-1)/8.f));
            s.weaponTrack(b.tick,1,end,2.18f,{.30f,.87f,1.12f,.74f*fade},"source/eff_com_blur_belt01");
            if(u>=0)
                s.glow(end,3.45f+u*.42f,{.59f,.94f,1,.72f*fade},"source/eff_common_hitshock00",k*.13f);
        }
    }
    if (rest>0) s.shadow(club(Y*4.1f),4.f*rest);
}

static void reachClub(Rig &rig, const Phoenix::Fight &b, Phoenix::Frame body)
{
    using namespace Phoenix;
    if (b.nightMove()!=Fight::NightMove::Triple || !(b.phase==Phase::Orbit || b.vulnerable())) return;
    const float t=b.motionFrame(b.vulnerable() ? float(b.trialContact()+b.tick-b.tiredStart) : float(b.frame));
    float w=0;
    for (int hit : Fight::ClubHits)
        w+=Phoenix::ease((t-hit+15)/14)*(1-Phoenix::ease((t-hit-1)/12));
    if (w<=0) return;
    int upper=rig.id.at("UpperArm_R"), elbow=rig.id.at("ForeArm_R"), hand=rig.id.at("Hand_R");
    Vec grip=body(Animate::xyz(XMVector3TransformCoord(v(.78f,-.03f,.09f),rig.world[hand])));
    Vec delta=b.strikePoint()+unit(Y*.42f-cross(Y,b.look))*4.55f-grip;
    float reach=len(delta);
    Vec push=unit(delta,b.look)*((reach-15.f)*w);
    push.y=std::max(1.9f-grip.y,push.y);
    V offset=vectorOf({dot(push,body.x),dot(push,body.y),dot(push,body.z)})/dot(body.y,body.y);
    offset=XMVectorSetW(offset,0);
    for (int j=0;j<rig.N;++j)
    {
        if (rig.child(j,hand)) rig.world[j].r[3]+=offset;
        else if (j==elbow) rig.world[j].r[3]+=offset*.54f;
        else if (j==upper) rig.world[j].r[3]+=offset*.12f;
    }
}

// The left arm crosses in front of the chest on roll key 34.5.
// Let the forearm carry the fist through the locked bearing. The club
// stays in the opposite hand throughout the roll and cannot score a hit.
static void sweepTitan(Rig &rig,const Phoenix::Fight &b,Phoenix::Frame body)
{
    using namespace Phoenix;
    if (b.nightMove()!=Fight::NightMove::Spin || !(b.phase==Phase::Orbit || b.vulnerable())) return;
    float d=b.vulnerable() ? float(b.tick-b.tiredStart) : float(b.frame-b.trialContact());
    float w=Phoenix::ease((d+13)/11)*(1-Phoenix::ease((d-1)/10));
    if (w<=0) return;
    Vec arc=b.strikePoint()-b.court;
    float a=std::clamp(-d*.135f,-1.29f,1.38f);
    Vec radial=flat(arc)*std::cos(a)+cross(Y,arc)*std::sin(a);
    Vec direction=unit(radial,b.look);
    Vec tangent=cross(Y,direction);
    Vec target=b.court+radial+Y*(arc.y-.23f*d)+tangent*3.12f-direction*1.35f;
    const float scale=dot(body.y,body.y);
    auto local=[&](Vec p) { return vectorOf({dot(p,body.x),dot(p,body.y),dot(p,body.z)})/scale; };
    const V center=v(.64f,0,.20f);
    auto fist=[&]() { return XMVector3TransformCoord(center,rig.world[rig.id.at("Hand_L")]); };
    V at=local(target-body.p);
    V axis=at-rig.pos("UpperArm_L");
    rig.bend("UpperArm_L","ForeArm_L",rig.pos("UpperArm_L")+axis+v(.36f,-.24f,0),w);
    rig.bend("ForeArm_L","Hand_L",at,w);
    rig.bend("Hand_L","FingerC1_L",at,w);
    V delta=XMVectorSetW(at-fist(),0)*w;
    int upper=rig.id.at("UpperArm_L"), elbow=rig.id.at("ForeArm_L"), hand=rig.id.at("Hand_L");
    for (int j=0;j<rig.N;++j)
    {
        if (rig.child(j,hand)) rig.world[j].r[3]+=delta;
        else if (j==elbow) rig.world[j].r[3]+=delta*.54f;
        else if (j==upper) rig.world[j].r[3]+=delta*.12f;
    }
}

// The first two stretchy joints stay at the shoulder. Distribute the
// remaining reach across the arm and move all the fingers with the wrist.
static void reachMother(Rig &rig, const Phoenix::Fight &b, Phoenix::Frame body, float t)
{
    using namespace Phoenix;
    using Move=Fight::NightMove;
    if (b.phase!=Phase::Orbit && !b.vulnerable()) return;
    const bool roll=b.nightMove()==Move::Sweep;
    if (!roll && b.nightMove()!=Move::Stretch) return;
    float d=t-(roll ? Fight::SweepHit : Fight::StretchHit);
    float w=Phoenix::ease((d+14)/11)*(1-Phoenix::ease((d-2)/12));
    if (w<=0) return;
    auto stretch=[&](const S &suffix) {
        int hand=rig.id.at("Hand"+suffix);
        Vec wrist=body(Animate::xyz(rig.pos("Hand"+suffix)));
        Vec point=b.strikePoint();
        Vec target;
        if (roll)
        {
            // The left arm is coming across the camera on the active
            // key. Carry the opposite hand with the same arm span.
            float a = std::clamp(.135f*d,-1.6f,1.6f);
            Vec face = flat(point)-cross(Y,b.look)*2.65f;
            target = (face*std::cos(a)+cross(Y,face)*std::sin(a))*(suffix=="_L" ? 1.f : -1.f)+Y*point.y;
        }
        else
        {
            // The active palm is already descending at contact. Recoil
            // starts below the guard, with no pose parked on the ground.
            float rise=std::clamp(-d*1.78f,-5.4f,14.f);
            target=point+Y*(2.28f+rise)-b.look*(5.16f+.047f*d*d);
            target.y=std::max(target.y,1.56f);
        }
        Vec delta=(target-wrist)*(w/dot(body.y,body.y));
        V shift=vectorOf({dot(delta,body.x),dot(delta,body.y),dot(delta,body.z)});
        V shoulder=rig.pos("Arm"+suffix);
        V end=rig.pos("Hand"+suffix)+shift;
        for (int i=1;i<=4;++i)
        {
            float u=.2f*i;
            V &joint=rig.world[rig.id.at("Arm"+std::to_string(i)+suffix)].r[3];
            joint += shift*Phoenix::ease(u);
            if (!roll)
            {
                float bend=.82f-.39f*Phoenix::ease((d+10)/10);
                V bow=v(.24f,bend,0)*(4*u*(1-u));
                joint=mix(joint,mix(shoulder,end,u)+bow,w);
            }
        }
        for (int i=0;i<rig.N;++i)
            if (rig.child(i,hand)) rig.world[i].r[3] += shift;
    };
    stretch(!roll && b.leftPunch() ? "_L" : "_R");
    if (roll) stretch("_L");
}

static void splash(Phoenix::Scene &s, Phoenix::Vec at, int age, float size)
{
    using namespace Phoenix;
    if (age<0 || age>=34) return;
    float t=age/34.f;
    float fade=1-Phoenix::ease(t);
    float r=size*(1.2f+8*t);
    if (s.sourceEffects) {
        // The two native liquid sheets turn with the impact. Keep spray
        // occluded by the surviving ice floes and the edge of the stage.
        for (int j=0;j<2;++j) {
            auto &spray=s.sprite(j?"source/eff_com_liquid01":"source/eff_com_liquid00",
                                 Color{.58f,.81f,1,.72f*fade});
            for(int k=0;k<6;k++) {
                Vec dir=radial(k*Pi/3.f+j*.48f);
                float h=(2.5f+k%3)*size*std::sin(t*Pi);
                s.quad(spray,at+dir*(r*.66f)+Y*h,cross(Y,dir)*(r*.57f),Y*h+dir*(r*.32f));
            }
        }
    }
    auto &foam=s.batch("eff_com_ray_ring05",Mode::Glow,{.54f,.83f,1,.8f*fade});
    for (int i=0;i<2;++i)
    {
        float d=r*(1.35f-.5f*i);
        s.quad(foam,at+Y*.12f,{d,0,0},{0,0,d});
    }
    auto &mist=s.batch("eff_boss_chn_smoke1",Mode::Alpha,{.74f,.93f,1,.80f*fade});
    for (int j=0;j<13;++j)
    {
        Vec dir=radial(j*2.39996f);
        float h=size*(.42f+(.45f+.14f*(j%4))*std::sin(Pi*std::sqrt(t)));
        s.quad(mist,at+dir*(r*.39f)+Y*(.65f*h),s.camera.right*h*1.27f,Y*(1.56f*h));
    }
    auto &spray=s.batch("eff_spsonic_tail",Mode::Alpha,{.68f,.89f,1.f,.94f*fade});
    for (int j=0;j<72;++j)
    {
        Vec dir=radial(j*2.39996f);
        float vx=3.8f+j%7, vy=7.1f+1.9f*((j*5)%9);
        float y=t*(vy-25*t);
        if (y<0) continue;
        Vec point=at+(dir*(.66f+.13f*(j%4)+vx*t)+Y*y)*size;
        Vec along=unit(dir*vx+Y*(vy-50*t),Y);
        s.quad(spray,point,along*(size*(.107f+.54f*std::exp(-t*10))),
               unit(cross(along,s.camera.forward),Y)*(.046f*size));
    }
}

// Reuse the night map's intact meshes and their companion fracture
// sections. Each has a shared pivot. Only the first shock hits these props.
static void nightScenery(Phoenix::Scene &s, const Phoenix::Fight &b)
{
    using namespace Phoenix;
    if (b.trial!=2) return;
    if (!s.data.meshes.contains("ho/berg/0")) return;
    // Place shelves in open channels sampled from the actual coastline.
    // Broken groups cluster around outcrops, leaving long gaps of open sea.
    struct Island { float x,z,scale; int shape, teeth; };
    constexpr Island islands[]={{-43,3,1.04f,0,2},{-49,10,.49f,1,1},
        {-34,-18,.81f,2,2},{-26,-38,1.47f,3,3},{-4,-52,.72f,1,1},
        {6,-57,1.25f,0,2},{32,-22,.87f,3,3},{38,-17,.46f,2,1},
        {56,-12,1.28f,1,3},{44,23,.69f,3,2},{23,32,.62f,0,1},
        {8,44,1.12f,2,3},{-26,48,1.08f,3,3},{-33,54,.45f,1,1},
        // Offshore ice remains after the inner shelves break. Irregular
        // groups follow the open water beyond the coastal rock outcrops.
        {0,95,1.75f,3,3},{19,73,.92f,2,1},{24,91,1.32f,0,2},
        {58,101,2.28f,1,3},{47,82,.87f,2,1},{53,53,1.66f,0,3},
        {65,38,.72f,3,1},{73,19,1.11f,1,2},{91,-24,1.38f,2,3},
        {65,-37,1.47f,0,2},{82,-47,2.16f,3,3},{101,-58,.96f,1,1},
        {53,-53,1.12f,1,1},{82,-82,1.81f,2,3},{37,-65,1.24f,3,2},
        {19,-73,.54f,0,1},{-67,-67,.67f,3,1},{-65,-38,1.06f,2,2},
        {-76,0,.85f,1,1},{-73,19,1.34f,3,2},{-101,58,1.86f,0,3},
        {-67,67,1.13f,2,2},{-82,82,2.32f,3,3},{-38,65,.73f,1,1},
        {-47,82,1.26f,2,2},{-30,113,2.08f,0,3}};
    int i=0;
    for (auto &island : islands)
    {
        Vec center{island.x,Fight::Sea,island.z};
        float phi=std::atan2(island.x,island.z);
        Vec dir=unit(flat(center)), side=cross(Y,dir);
        float scale=island.scale;
        int delay=Fight::WaveTicks+int((len(flat(center))-Fight::DomeRange)*.6f);
        const bool offshore=len(flat(center))>65.f;
        int age=offshore || b.breakAt<0 ? -1 : b.tick-b.breakAt-delay;
        int k=i++;
        if (age>=56) continue;
        if (offshore && dot(center-s.camera.eye,s.camera.forward)<-12.f*scale) continue;

        float t=std::max(0,age)/60.f;
        if (age>=0)
        {
            splash(s,center+dir*4,age-17,1.02f);
            // Smaller fragments of the stage's breakable iceberg are
            // flung out of the seams between the three main segments.
            for (int j=0;j<3 && age<35;++j)
            {
                float spin=phi+2.094f*j+k*1.4f;
                Vec axis=radial(spin);
                float u=age/35.f;
                float size=.32f*scale*(1-Phoenix::ease((u-.64f)/.36f));
                if (size<.015f) continue;
                Vec p=center+axis*(1+7*u)+dir*(6*u)+Y*(1+u*(19+2*j-24*u));
                auto frag=Phoenix::Frame::face(p,axis,size,spin+u*5);
                frag.p+=p-frag(-Y*5);
                s.model("ho/break/ice"+std::to_string((k+j)%6+1),frag,false,{},true);
            }
        }
        for (int j=0;j<island.teeth;++j)
        {
            int seed=37*k+j*13;
            float f=j ? (j==1 ? .63f : .49f) : 1.f;
            float skew=j==0 ? 0.f : j==1 ? 2.92f : -2.55f;
            float tilt=(seed%7-3)*(j ? .18f : .113f);
            float yaw=phi+seed*1.28f;
            float bob=(b.tick-std::max(0,age))*.048f+seed;
            Vec offset=side*(skew*scale)+dir*(j ? .96f*scale : 0)+Y*(.13f*std::sin(bob)-.12f);
            float size=scale*f*(1-Phoenix::ease((t-.56f)/.35f));
            if (size<.01f) continue;
            Vec launch=(dir*(8.f+seed%9)+side*(3.04f*skew)+Y*(8.f+seed%7-31*t))*t;
            float turn=t*(2.5f+.5f*(seed%7))*(j==1 ? -1 : 1);
            auto frame=Phoenix::Frame::face(center+offset+launch,radial(yaw+.55f*turn),
                                size,tilt+.048f*std::sin(bob*.61f)+turn);
            s.model("ho/berg/"+std::to_string(j ? (island.shape+j)%4 : island.shape),frame,false,{},true);
        }
    }
}

static void nightWarning(Phoenix::Scene &s,const Phoenix::Fight &b,Phoenix::Vec socket,Phoenix::Vec chest)
{
    using namespace Phoenix;
    if (b.phase!=Phase::Orbit || b.nightMove()!=Fight::NightMove::Wave) return;
    int remaining=Fight::WaveHit-b.frame;
    if (remaining>66 || remaining<=0) return;
    float t=(66-remaining)/66.f;
    float power=Phoenix::ease(t*1.9f)*(.48f+.52f*t);
    int style=b.waveStyle();
    Color tint=style==0 ? Color{.17f,.69f,1.48f} : style==1 ? Color{.13f,1.13f,.82f} :
                                                      Color{.54f,.66f,1.49f};
    Vec core=lerp(chest,socket,.16f);
    if (s.sourceEffects) {
        s.glow(socket,(5.f+9.f*t),tint.alpha(.67f*power),"source/eff_em_titn_shockwave_ray00",t*1.3f);
        s.glow(core,12.f+8.f*t,tint.alpha(.40f*power),"source/eff_com_blur_belt03",t*2.1f,.47f);
    }
    s.glow(core,10+12*t,tint.alpha(.84f*power));
    for (int j=0;j<3;++j)
    {
        float u=std::fmod(t*1.52f+j/3.f,1.f);
        float size=9.f+17.f*u;
        s.glow(core,size,tint.alpha(.73f*power*std::sin(Pi*u)),"eff_boss_chn_shockwave",u*.22f,.83f);
    }
    s.glow(socket,3.1f+7.8f*t,tint.alpha(power),"ap/eff_em_titn_weapon_light00",t*4.5f);
    // The energy originates on Titan and streams out from his chest
    // and striking arm. Accelerate the pulses into the actual impact.
    auto &quads=s.batch("eff_spsonic_tail",Mode::Glow,tint.alpha(.91f*power));
    for (int k=0;k<55;++k)
    {
        float u=std::fmod(k*.618f+1.3f*t+1.16f*t*t,1.f);
        Vec source=k%3 ? core : socket;
        float phi=k*2.39996f+u*.83f;
        Vec dir=unit(radial(phi)+Y*(.8f*std::sin(k*25.f)-.28f));
        Vec p=source+dir*((k%3 ? 7.2f : 2.6f)+u*u*(6+7*t));
        Vec along=unit(dir+cross(Y,dir)*.49f);
        float weight=std::sin(Pi*u);
        s.quad(quads,p,along*((.82f+2.42f*t)*weight),
               unit(cross(along,s.camera.forward),Y)*(.183f*weight));
    }
    for (int i=0;i<3;++i)
    {
        float u=std::fmod(t+t*t*1.5f+i/3.f,1.f);
        float radius=6+u*(7.f+7*t);
        float a=power*std::sin(Pi*u);
        s.quad(s.batch("eff_com_ray_ring05",Mode::Glow,tint.alpha(.9f*a)),
            flat(core)+Y*(.2f+u*.45f),Vec{radius,0,0},Vec{0,0,radius});
    }
}

// A pressure pulse distorts small patches of the scene, then tears
// into wind. Nothing is drawn across the transparent centre. All
// streamers share the original impact tick and the same depth test.
static void slamFront(Phoenix::Scene &s,const Phoenix::Fight &b)
{
    using namespace Phoenix;
    const int age=b.tick-b.waveAt;
    if (age<0 || age>=Fight::WaveTicks+17) return;
    const int style=b.pressureStyle();
    const bool burst=style==1, swirl=style==2;
    auto &cam=s.camera;
    const float fade=1-Phoenix::ease((age-12.f)/21.f);
    const float u=Phoenix::sat(age/float(Fight::WaveTicks));
    const float radius=b.waveRadius()+.49f*std::max(0,age-Fight::WaveTicks);
    const Vec base=b.slamOrigin+Y*.29f;
    const Color tint=b.trial==1 ? Color{.18f,1.05f,.83f} : Color{.49f,.78f,1.13f};
    auto noise=[](int k) { float a=k*1.32471796f; return a-std::floor(a); };
    // All four batches must stay valid while the ribbons are emitted.
    if (s.commands.size()<s.count+5) s.commands.resize(s.count+5);
    auto &air=s.batch("eff_boss_chn_shockwave",Mode::Alpha,{});
    air.refract=true;
    auto &mist=s.batch("eff_boss_chn_smoke1",Mode::Glow,
                      burst ? tint.alpha(.61f*fade) : Color{.73f,.89f,1,.24f*fade});
    auto &jets=s.batch("eff_spsonic_tail",Mode::Glow,
                      burst ? tint.alpha(.73f*fade) : Color{.84f,.94f,1,.55f*fade});
    auto &sparks=s.batch("eff_spsonic_tail",Mode::Glow,{.82f,1,1,.92f*fade});
    // Fan the release over the curved volume. The fast ribbons climb
    // and curl independently, with their leading curls at the hit front.
    const int count=swirl ? 38 : burst ? 84 : 31;
    for (int i=0;i<count;++i)
    {
        const float seed=noise(37*i+13), size=noise(83*i+2);
        const float phi=i*2.399963f+.45f*seed;
        // Interleave the ground stream, shoulders, and crown. The
        // same expanding air front now peels off the whole silhouette.
        const float level=burst ? (i%7+.15f+.71f*size)/7.f :
            (i%3==1 ? .14f+.35f*size : .018f+.113f*size);
        const float spin=(swirl ? 1.18f : burst ? .51f : .19f)*(seed+.47f)*(swirl || i%2 ? 1 : -1);
        const float scale=std::min(1.f,radius*.113f);
        const float length=(swirl ? .79f : .23f+.37f*size)*std::min(1.f,19.f/radius);
        const float head=1.f-.14f*seed;
        auto point=[&](float t) {
            float h=level*(.68f+.32f*t)+.043f*std::sin(t*5+phi+u*3);
            if (burst) h=std::clamp(h+.085f*std::sin(Pi*t)*(seed-.34f),.006f,.994f);
            float k=head-length*(1-t);
            float a=phi+spin*(u*.57f+t-1);
            Vec dir=radial(a);
            return base+(dir*(Fight::domeWidth(h)*k)+Y*(std::max(.006f,h)*Fight::DomeAspect))*radius;
        };
        Vec last=point(0);
        for (int j=0;j<=9;++j)
        {
            float t=j/9.f;
            Vec p=point(t), dir=unit(point(t+.035f)-p,Y);
            Vec across=unit(cross(dir,cam.eye-p),cam.up);
            float envelope=std::sin(Pi*t);
            float width=scale*(.44f+size*.62f)*envelope*Phoenix::ease(len(cam.eye-p)/14.f);
            float x=dot(across,cam.right), y=-dot(across,cam.up);
            int k=int(air.vertices.size());
            for (int sign : {-1,1})
                air.vertices.push_back({p+across*(sign*width*1.85f),float(sign),.36f*fade*envelope,{x,y,0}});
            if (j) for (int idx : {-2,-1,0,0,-1,1}) air.indices.push_back(uint16_t(k+idx));
            // The curved quads share their end vertices. Sample a single
            // streak along its length instead of nine repeated sprites.
            k=int(jets.vertices.size());
            for (int sign : {-1,1})
                jets.vertices.push_back({p+across*(sign*width*(burst ? .88f : .34f)),t,sign<0?0.f:1.f});
            if (j) for (int idx : {-2,-1,0,0,-1,1}) jets.indices.push_back(uint16_t(k+idx));
            if (j==7 && (burst ? i%2==0 : i%3!=1))
            {
                float r=(1.15f+2.4f*seed)*scale;
                s.quad(mist,p,cam.right*r*(1+size),cam.up*r*(burst ? 1.25f : .68f));
            }
            if (j==9 || (burst && j==6))
            {
                const float d=(.42f+seed*1.55f)*scale;
                s.quad(sparks,p+across*(size-.5f)*3,unit(p-last,dir)*d,across*(.053f+.121f*size));
            }
            last=p;
        }
    }
    // Smaller tongues lift off the paving between the radial jets.
    if (burst)
    {
        auto &curl=s.batch("eff_boss_chn_smoke1",Mode::Glow,tint.alpha(.66f*fade));
        for (int j=0;j<49;++j)
        {
            Vec dir=radial(j*2.4f+.2f*age*.01f);
            float h=(1.2f+4.1f*noise(j*11))*std::min(1.f,radius*.17f);
            float layer=j%3 ? .91f*noise(47*j+3) : .02f;
            Vec at=base+dir*(radius*Fight::domeWidth(layer)*(.72f+.22f*noise(79*j+1)))+
                Y*(h*.54f+layer*Fight::DomeAspect*radius);
            s.quad(curl,at,cam.right*h*.53f,unit(Y+dir*(.54f+.5f*u))*h);
        }
    }
}

// Both trials use the original enemy skeletons. Match the attack's
// contact to the 60 Hz simulation and play each native recovery to rest.
static void nightWorld(Phoenix::Scene &s, Phoenix::Fight &b, Rig &rig, float seconds, Animate &anim)
{
    using namespace Phoenix;
    using P = Phoenix::Phase;
    const bool titan = b.trial == 1;
    using Move=Fight::NightMove;
    const Move move=b.nightMove();
    const char *attack=move==Move::Spin ? "spin" : move==Move::BodySlam ? "jump" :
                       move==Move::Sweep || move==Move::Wave ? "sweep" : "strike";
    if (move==Move::Wave && b.waveStyle()==2 && rig.clips.contains("jumpWave")) attack="jumpWave";
    if (move==Move::Wave && b.waveStyle()==0 && rig.clips.contains("sideWave")) attack="sideWave";
    if (b.leftPunch()) attack="strikeLeft";
    const bool jump=b.phase==P::Orbit && move==Move::BodySlam;
    const float t = float(b.frame);
    const auto duration = [&](const char *clip) { return float(rig.clips.at(clip).size() / rig.N - 1) * 2; };
    const auto layer = [&](const char *clip, float tick, float weight) {
        rig.layer(clip, tick / 60.f, weight, false);
    };
    s.count = 0;
    s.fire = 0;
    s.lightOrigin = b.bird;
    s.playerRoot = b.sonic;
    int blend=b.phase==P::Rush ? (b.liveFinish ? 12 : 8) :
              b.phase==P::Orbit && !b.strikes ? 16 : 0;
    rig.beginSample(b.tick,b.frame,blend);
    rig.layer("guard", b.tick / 60.f, 1, true);
    if (b.phase == P::Arrival)
    {
        // The airborne loop has no root travel. Apply the fall separately
        // from the foot solve so the soles only meet the floor at impact.
        float dt = t-Fight::DropTime;
        float roar = t-Fight::TrialRoar;
        float release = Phoenix::ease((t-207)/69);
        float yaw = -.47f + .61f * Phoenix::ease(t/198);
        float height = b.dropHeight();
        float push = Phoenix::ease((dt+6)/86);
        Vec dolly = radial(yaw) * (57.f - 13.f * push) + Y*(6.7f+.46f*height);
        Vec aim = Y*((titan ? 13.9f : 13.2f)+.85f*height);
        // Leave room for the overhead reach and the second, smaller
        // hop in the original Big Mother roar.
        if (!titan)
        {
            float lift = Phoenix::ease((t-96)/39) * (1-Phoenix::ease((t-172)/42));
            dolly += radial(yaw)*(6.f*lift);
            aim.y += 5.6f*lift;
        }
        if (dt>=0 && dt<30)
        {
            float kick = std::exp(-.107f*dt)*(1-Phoenix::ease(dt/30));
            Vec shake = Vec{.46f*std::sin(1.67f*dt),-1.24f*std::cos(1.21f*dt),0}*kick;
            dolly = dolly-shake*.61f;
            aim += shake;
        }
        dolly.x += 8.5f * Phoenix::ease((t-175)/43);
        s.camera.tracking = false;
        Vec arm = unit(b.sonic-b.bird);
        s.camera.aim(lerp(dolly,b.sonic+arm*10.2f+Y*3.5f+Vec{1.45f,0,0},release),
                     lerp(aim,lerp(b.sonic,b.bird,.48f)+Y*1.15f,release),49+13*release);
        const float lead = titan ? 2.f : 7.f;
        const float w = 1-Phoenix::ease((roar+5)/15);
        layer("intro",t*duration("intro")/Fight::DropTime,w);
        if (rig.clips.contains("land") && dt>=-lead)
        {
            float at = dt<=4 ? lead+dt : lead+4+(dt-4)*1.75f;
            layer("land",at,w);
        }
        layer("roar",roar,(1-w)*(1-Phoenix::ease((roar-138)/32)));
    }
    else
    {
        if (b.phase == P::Results)
            s.resultMark = s.camera.victory(b,seconds);
        else if (b.finisher())
            nightCamera(s,b);
        else
            s.camera.follow(b);
        if (b.finisher() && rig.clips.contains("finish"))
        {
            rig.layer("dazed", (b.tick - b.tiredStart) / 60.f, 1, true);
            layer("finish", b.nightKey()*2, b.phase == P::Rush ? Phoenix::ease(t/8) : 1);
            if (float u = b.trialRise(); u > 0)
            {
                if (titan)
                {
                    // Revival starts standing. First roll the shoulders
                    // off the floor, tuck the knees and lean onto the
                    // free palm. Straighten the legs under that weight.
                    std::array<Pose,256> down;
                    std::copy(rig.pose.begin(),rig.pose.end(),down.begin());
                    float rise=Phoenix::ease((u-.32f)/.65f);
                    layer("rise",duration("rise")*rise,1);
                    const int spine=rig.id.at("Spine"), left=rig.id.at("UpperArm_L");
                    const int legL=rig.id.at("Thigh_L"), legR=rig.id.at("Thigh_R");
                    for (int i=0;i<rig.N;++i)
                    {
                        float w=Phoenix::ease((u-.05f)/.60f);
                        if (rig.child(i,left)) w=Phoenix::ease(u/.54f);
                        else if (rig.child(i,spine)) w=Phoenix::ease(u/.43f);
                        else if (rig.child(i,legL)) w=Phoenix::ease((u-.12f)/.52f);
                        else if (rig.child(i,legR)) w=Phoenix::ease((u-.22f)/.53f);
                        rig.pose[i]=Rig::interpolate(down[i],rig.pose[i],w);
                    }
                }
                else layer("rise",duration("rise")*u,Phoenix::ease(u/.69f));
                rig.layer("guard", b.tick/60.f, Phoenix::ease((u-.78f)/.22f), true);
            }
        }
        else if (b.phase == P::Orbit)
        {
            float source=b.attackTime(t);
            if (move==Move::Wave && b.waveStyle()==2)
                source=t<=Fight::WaveHit ? 124*t/Fight::WaveHit : 124+(t-Fight::WaveHit);
            float enter=Phoenix::ease(t/(titan ? 14.f : 17.f));
            float leave=Phoenix::ease((b.moveLength()-t)/(titan ? 20.f : 23.f));
            layer(attack,source,enter*leave);
            const float age=float(b.tick-b.waveAt);
            if (age<21)
            {
                float kick=std::exp(-age*.13f)*(1-Phoenix::ease(age/21));
                Vec offset=Vec{.34f*std::sin(2.4f*t),-.75f*std::cos(1.77f*t),0}*kick;
                auto &c=s.camera;
                c.aim(c.eye+offset,c.eye+c.forward*20-offset,c.fov);
            }
            if ((jump || (move==Move::Wave && b.waveStyle()==2)) && !b.view.manual)
            {
                float pan=Phoenix::ease((t-26)/36)*(1-Phoenix::ease((t-74)/36));
                auto &c=s.camera;
                c.aim(c.eye+unit(flat(b.sonic))*1.1f*pan,c.eye+c.forward*20+Y*(pan*1.65f),c.fov+pan*6);
            }
        }
        else if (b.phase == P::Down || b.phase == P::Results)
        {
            rig.layer("dazed", b.tick / 60.f, 1, true);
            layer("defeated", b.phase == P::Results ? duration("defeated") : t,
                  b.phase == P::Results ? 1 : Phoenix::ease(t/10));
        }
        else if (b.vulnerable() || b.phase == P::Rush)
        {
            const int since = b.tick - b.tiredStart;
            if (since < 12)
            {
                layer(attack,b.attackTime(float(b.trialContact()+since)),1);
            }
            rig.layer("dazed", since / 60.f, Phoenix::ease(since / 12.f), true);
            float age = float(b.tick - std::max(b.staggerTick, b.tiredStart));
            layer("flinch", age, Phoenix::ease(age/5)*(1-Phoenix::ease((age-8)/20))*.88f);
        }
    }
    rig.finishSample();
    rig.place("",v(),1,XMMatrixIdentity());
    Vec facing=unit(flat(b.look), Z);
    float offset = (titan ? .58f : .08f)*Fight::TrialScale;
    auto body = Phoenix::Frame::face(Y*offset,facing,(titan ? 2.05f : 2.2f)*Fight::TrialScale);
    if (titan)
    {
        // The simulation has already moved the stance. Remove just the
        // animation's horizontal Reference track, retaining hip sway.
        const auto ref=Animate::xyz(rig.pos("Reference"));
        body.p+=b.court-body.x*ref.x-body.z*ref.z;
        if (auto u=b.trialRise(); u>0)
        {
            // Pivot around the planted heels while the hips come over
            // them. The authored upright revival cannot supply this shift.
            Vec heels=(body(Animate::xyz(rig.pos("Foot_L")))+body(Animate::xyz(rig.pos("Foot_R"))))*.5f;
            Vec feet=lerp(b.court-b.axis*11.28f,b.nextStance()-b.axis*2.45f,Phoenix::ease(u/.72f));
            body.p+=flat(feet-heels)*((1-Phoenix::ease((u-.67f)/.33f))*Phoenix::ease(u/.09f));
            body.p+=(b.nextStance()-b.court)*Phoenix::ease((u-.67f)/.33f);
        }
    }
    if (titan && b.trialRise()>0)
    {
        float u=b.trialRise();
        float roll=Phoenix::ease(u/.25f)*(1-Phoenix::ease((u-.34f)/.25f));
        float press=Phoenix::ease((u-.10f)/.30f)*(1-Phoenix::ease((u-.48f)/.29f));
        auto hip=rig.pos("Hips");
        M tilt=tr(-hip)*rot(.39f*press,0,-.14f*roll)*tr(hip);
        int spine=rig.id.at("Spine");
        for (int i=0;i<rig.N;++i)
            if (rig.child(i,spine)) rig.world[i]=rig.world[i]*tilt;
        auto under=rig.pos("Hips");
        nightLimb(rig,"UpperArm_L","ForeArm_L","Hand_L",
                  under+v(2.56f,-.08f-1.11f*Phoenix::ease(u/.47f),-.28f),
                  v(1,.48f,-1),roll);
        for (int i=0;i<2;++i)
        {
            S side=i ? "_R" : "_L";
            V leg=rig.pos("Thigh"+side);
            float extend=Phoenix::ease((u-.11f)/.54f);
            V foot=leg+v(i ? -.37f:.43f,-.4f-.84f*extend,i ? -.34f:.50f);
            float tuck=Phoenix::ease((u-.04f-i*.032f)/.29f)*(1-Phoenix::ease((u-.49f)/.28f));
            nightLimb(rig,"Thigh"+side,"Calf"+side,"Foot"+side,foot,v(i ? -.39f:.39f,1,1),tuck*.98f);
        }
    }
    if (titan) reachClub(rig,b,body);
    if (titan) sweepTitan(rig,b,body);
    if (!titan) reachMother(rig,b,body,b.vulnerable() ? float(Fight::SweepHit+b.tick-b.tiredStart) : b.motionFrame(t));
    for (int i = 0; i < rig.N; ++i)
    {
        auto m = XMMatrixTranspose(rig.inv[i] * rig.world[i]);
        memcpy(&s.palette[i], &m, sizeof(SkinMatrix));
    }
    // The detached eye disk shares the head's bind space. Its standalone
    // track misses the procedural head motion applied to the club attack.
    if (titan && rig.id.contains("titn_eye") && rig.id.contains("Head1"))
        s.palette[rig.id.at("titn_eye")] = s.palette[rig.id.at("Head1")];
    auto joint = [&](const char *name) {
        XMFLOAT3 p;
        XMStoreFloat3(&p, rig.pos(name));
        return body({p.x,p.y,p.z});
    };
    if (titan && b.finisher() && rig.clips.contains("finish"))
    {
        float time = Fight::titanTime(b.phase == P::Rush ? t : Fight::GroundSlam + t);
        float weight = b.phase == P::Results ? 0.f : Phoenix::ease((time-36)/8) *
                       (1-Phoenix::ease((time-Fight::SlamKey)/32));
        Vec hips = joint("Hips"), spine = joint("Head") - hips;
        float pitch = weight*(b.titanTilt(time)-std::atan2(dot(spine,b.axis),spine.y));
        Vec y = body.y, z = body.z;
        body.y = y*std::cos(pitch) + z*std::sin(pitch);
        body.z = z*std::cos(pitch) - y*std::sin(pitch);
        body.p += lerp(hips,b.titanCenter(time),weight)-joint("Hips");
    }
    auto first = s.count;
    s.model(titan ? "ap/boss" : "ho/boss", body, true);
    body.p.y += seatNightBoss(s,b,rig,first);
    s.bossFirst=first;
    s.bossEnd=s.count;
    if (titan) touchTitan(s,b,first,anim);
    if (titan) trialClub(s,b,rig,body);
    if (titan && b.finisher() && b.phase != P::Results)
        s.playerRoot = lerp(anim.limb("Hips"),anim.limb("Spine1"),.73f);
    s.shadow(joint("Hips"), 10*Fight::TrialScale);
    if (b.phase==P::Results || (b.phase==P::Down && b.trialRise()<.48f))
    {
        float weight=(b.phase==P::Results ? 1.f : Phoenix::ease(t/11))*(1-Phoenix::ease(b.trialRise()/.48f));
        for (const char *name : {"Foot_L","Foot_R","Hand_L","Hand_R","Spine1"})
        {
            Vec at=joint(name);
            float radius=(name[0]=='S' ? 9.f : 4.3f)*weight*(1-Phoenix::ease((at.y-4)/6));
            if (radius>.05f) s.shadow(flat(at),radius);
        }
    }
    if (titan && (b.phase==P::Orbit || b.vulnerable() || (b.phase==P::Arrival && b.frame>=Fight::DropTime)))
    {
        for (const char *name : {"Foot_L","Foot_R"})
            s.shadow(flat(joint(name))+facing*1.15f,5.3f);
    }
    nightScenery(s,b);
    if (b.phase != P::Results && !b.inside() && !b.waterLanding) s.shadow(b.sonic,3);
    if (b.phase != P::Results)
    {
        if (!titan && b.finisher())
        {
            s.fire = b.flareUp();
            s.lightOrigin = lerp(joint("UpBelly"),joint("DownBelly"),.5f);
            if (b.inside()) s.playerRoot = s.lightOrigin;
        }
        if (b.finisher()) nightEffects(s,b);
        if (b.phase == P::Arrival && b.frame >= Fight::DropTime && b.frame < Fight::DropTime+48)
        {
            float u = (t-Fight::DropTime)/48;
            auto &cloud = s.batch("eff_boss_chn_smoke1",Mode::Alpha,
                titan ? Color{.77f,.70f,.60f,.59f*(1-u)} : Color{.81f,.93f,1,.82f*(1-u)});
            for (int i=0; i<38; ++i)
            {
                Vec dir = radial(i*2.399963f);
                float wave = Phoenix::sat(1.2f*u-(i%6)*.029f);
                float drift = (14.f+i%7)*wave*(2-wave);
                float size = .82f + (2.1f + (i%4)*.47f)*std::sqrt(wave);
                Vec center = dir*(5.1f+drift) + Y*(.48f+wave*(4.f+i%4));
                s.quad(cloud,center,s.camera.right*size*1.3f,s.camera.up*size);
            }
        }
        if (s.sourceEffects)
        {
            // Common night enemy aura, sampled at the current animated
            // torso. Keep the cold edge light behind the body and let
            // the player-owned finisher's gold take over on contact.
            // Big Mother has belly sockets in place of a head bone.
            Vec center=titan ? lerp(joint("Hips"),joint("Head"),.55f)
                             : lerp(joint("DownBelly"),joint("UpBelly"),.58f);
            if(!b.finisher() && b.phase!=P::Fall) {
                for(int layer=0;layer<2;layer++) {
                    auto &mist=s.sprite(layer?"source/eff_common_darkfire_pa16_00":"source/eff_common_smoke_pa16_00",
                        layer?Color{.9f,.9f,1.f,.47f}:(titan?Color{.25f,.81f,1.f,.15f}:Color{.83f,.25f,1.f,.16f}));
                    for(int j=0;j<8;j++){
                        float u=std::fmod(.011f*b.tick+.384f*j+.43f*layer,1.f);
                        Vec at=center+radial(j*2.4f+b.tick*.008f)*(titan?6.3f:7.f)+Y*(u*11.f-5.2f)+s.camera.forward*2.f;
                        int cell=int(u*16);
                        float w=(layer?4.45f:6.1f)*std::sin(Pi*u);
                        s.quad(mist,at,s.camera.right*w,s.camera.up*(w*1.29f),
                               .25f*(cell%4)+.002f,.25f*(cell/4)+.002f,.246f,.246f);
                    }
                }
            }
            if (b.phase==P::Orbit) {
                int dt=b.frame-b.trialContact();
                if (move==Move::Wave || move==Move::BodySlam) {
                    if(dt>=0 && dt<24) {
                        float u=dt/24.f, r=6.f+u*26.f;
                        Vec at=flat(joint("Hips"))+Y*.22f;
                        Color tint=titan?Color{.58f,.91f,1.f}:Color{.85f,.8f,1.f};
                        s.quad(s.sprite("source/eff_com_shockwave03",tint.alpha(.78f*(1-u))),
                               at,Vec{r,0,0},Z*r);
                        s.glow(at+Y*1.5f,9.f+u*9.f,tint.alpha(.72f*(1-u)*(1-u)),
                               titan?"source/eff_em_titn_shockwave_ray00":"source/eff_common_ray01");
                    }
                } else if (move!=Move::Triple && dt>=-11 && dt<=9) {
                    Vec fist=joint(titan || b.leftPunch()?"Hand_L":"Hand_R");
                    float w=Phoenix::ease((dt+11)/6.f)*(1-Phoenix::ease((dt-1)/8.f));
                    if(titan) s.weaponTrack(b.tick,2,fist,2.04f,{.35f,.93f,1.12f,.61f*w},"source/eff_com_blur_belt02");
                    if(dt>=0) s.glow(fist,3.7f+.22f*dt,{.86f,.81f,1,.64f*w},"source/eff_common_hitshock00");
                }
            }
            if (!titan && b.phase==P::Rush) {
                int dt=b.frame-Fight::Breakout;
                if(dt>=0 && dt<21){
                    // em_dark_recb_sp_damage, centered on the rupturing
                    // belly. Multiple sheets share the same release tick.
                    Vec at=s.lightOrigin-s.camera.forward*4.8f;
                    float u=dt/21.f;
                    s.glow(at,8+u*17,Color{1,.78f,.44f,.83f*(1-u)},"source/eff_com_shockwave03",u*.83f);
                    s.glow(at,10+u*6,white.alpha(1-u),"source/eff_common_hitshock00");
                    for(int j=0;j<8;++j)
                        s.glow(at+radial(j*2.4f)*(6+u*16)+Y*(u*(j%5)*3),2.7f,white.alpha(1-u),"source/eff_com_star00",j+u);
                }
            }
        }
        if (titan) nightWarning(s,b,joint("Hand_R"),lerp(joint("Hips"),joint("Head"),.6f));
        slamFront(s,b);
        if (b.waterLanding && b.frame>=Fight::Land)
            splash(s,flat(b.sonic)+Y*Fight::Sea,b.frame-Fight::Land,1.f);
        s.effects(b);
    }
}

#include "city_world.inl"

static void drawWorld()
{
    auto &r = *runtime;
    auto &bank = *resources;
    const bool reverseDepth = g_viewport.minDepth > g_viewport.maxDepth;
    auto &passes = bank.pipelines[{g_renderTarget->format, g_renderTarget->sampleCount, reverseDepth}];
    if (!passes.solid)
        passes.create(reverseDepth);
    auto fight = r.state();
    auto &terrain = fight.trial ? bank.trials[fight.trialSlot()] : bank.landscape;
    const bool pressure=fight.trial && !fight.cityTrial && fight.phase==Phoenix::Phase::Orbit &&
        (fight.nightMove()==Phoenix::Fight::NightMove::Wave ||
         fight.nightMove()==Phoenix::Fight::NightMove::BodySlam);
    bank.prepareCry(pressure || (!fight.trial && fight.phase == Phoenix::Phase::Arrival &&
                    fight.roarAge() < Phoenix::Fight::Pulses.back() + Phoenix::Fight::PulseLife));
    auto &scene = r.scene;
    scene.sourceEffects = current->sourceEffects;
    if (fight.tick<2)scene.track=Phoenix::Scene::Track{};
    Battle motion;
    const bool results = fight.phase == Phoenix::Phase::Results;
    const float seconds = results && rankStart ? float(titanMillis() - rankStart) * .001f : 0.f;
    const float stageTick = fight.tick + seconds * 60;
    M orientation = results ? XMMatrixIdentity() : poseSonic(current->sonic, fight, motion);
    Animate animator{r.phoenix, current->sonic};
    if (!fight.trial)
    {
        using P = Phoenix::Phase;
        // Preserve the actual wing stroke on banks, re-ignition and
        // a charged attack that interrupts a flight instead of burnout.
        int duration = fight.phase==P::Rush ? (fight.liveFinish ? 15 : 7) :
                       fight.phase==P::Bank ? 6 : fight.phase==P::Ignite ? 10 :
                       fight.phase==P::Recoil ? 5 : 0;
        r.phoenix.beginSample(fight.tick,fight.frame,duration);
    }
    r.strokeTick = -1;
    r.emitterSize = 0;
    r.flightPass = false;
    // The director loads Results under solid white. Leave its CSD and
    // animation clock running, but do not rebuild the hidden courtyard.
    // Resume well before the first partially transparent reveal frame.
    if (results && holdResults && seconds < .25f && Phoenix::Fight::revealRank(seconds) == 1.f)
    {
        ++current->serial;
        return;
    }
    scene.floor = fight.trial ? r.floors[fight.trialSlot()].get() : nullptr;
    if (fight.trial)
    {
        float lift = 0.f;

        if (fight.cityTrial)
            cityWorld(scene, fight, r.minions[fight.trialSlot()], seconds, animator);
        else {
            if (fight.trial == 2 && fight.phase == Phoenix::Phase::Down)
                lift = nightContact(animator,fight,r.data,*scene.floor);
            nightWorld(scene, fight, r.minions[fight.trialSlot()], seconds, animator);
        }
        motion.pos = vectorOf(fight.sonic);
        scene.playerRoot.y += lift;
        if (!fight.cityTrial && fight.trial == 1 && r.data.meshes.contains("ap/sail1"))
        {
            // Mykonos root_5per has four independent pivots. The animation
            // repeats after fifty source ticks at five percent playback speed.
            // Apply the court's nonuniform scale after the rotation.
            using namespace Phoenix;
            const Vec pivots[]={{180.1417f,51.6966f,110.4f},{189.1875f,48.6865f,-57.59f},
                                 {47.8494f,53.5867f,-144.5197f},{-166.0204f,-14.7076f,-470.3749f}};
            const Vec axes[]={{.92511f,0,-.37969f},{.96577f,0,-.25939f},
                               {.83061f,0,-.55686f},{.99615f,0,.08763f}};
            const char *keys[]={"ap/sail1","ap/sail2","ap/sail3","ap/sail4"};
            float angle=stageTick*(Phoenix::Pi/1000.f);
            for (int j=0;j<4;j++)
            {
                Vec axis=Phoenix::unit(axes[j]);
                auto turn=[&](Vec point) {
                    float c=std::cos(angle);
                    Vec v=point*c+cross(axis,point)*std::sin(angle)+axis*(Phoenix::dot(axis,point)*(1-c));
                    return Vec{v.x*3.3f,v.y*2.1f,v.z*3.3f};
                };
                Phoenix::Frame frame{turn({1,0,0}),turn(Y),turn(Z),pivots[j]};
                scene.model(keys[j],frame,false,{},true);
            }
        }
    }
    else
        scene.compose(fight, animator, g_viewport.width / g_viewport.height, seconds, true);
    if (!results)
        resultEntered = false;
    // The opening camera pulls back past Sonic before Arrival ends. Use
    // the same visibility for his body, light, shadow and aura throughout.
    const bool submerged = fight.waterLanding && fight.sonic.y < Phoenix::Fight::Sea - 1.25f;
    const bool actor = scene.playerRoot.y > -950.f && !submerged && !fight.inside() && (!results || poseResults(scene, seconds));
    auto &cam = scene.camera;
    V eye = vectorOf(cam.eye);
    r.camera = XMMatrixLookToRH(eye, vectorOf(cam.forward), vectorOf(cam.up));
    r.projection = XMMatrixPerspectiveFovRH(XMConvertToRadians(cam.fov),
                                            g_viewport.width / g_viewport.height, .12f, 1800.f);
    r.player = vectorOf(scene.playerRoot);
    ++current->serial;

    auto &cmd = g_commandLists[g_frame];
    auto &upload = g_uploadAllocators[g_frame];
    RenderInputSlot slot(0, sizeof(Vertex));
    StageFrame params{};
    float charge = fight.gold;
    if (fight.phase == Phoenix::Phase::Down)
        charge *= 1 - Phoenix::ease(fight.frame / 24.f);
    // Soften the near-field reflection while hovering just over the
    // wet mosaic. The full light follows the entrance high above it.
    const float hover = 1.35f + 1.5f * Phoenix::ease((scene.playerRoot.y - 2.5f) / 4.f);
    const bool landing = !fight.cityTrial && fight.trial == 2 && fight.phase == Phoenix::Phase::Down;
    const float strength = landing ? .5f + 2.35f*Phoenix::ease((scene.playerRoot.y-.55f)/4) :
                           fight.inside() ? 1.f + 4.f * scene.fire :
                           !actor ? 0.f : results ? hover : 2.85f + .55f * fight.boostWeight + 3.6f * charge;
    const float radius = 21.f + (results ? 0.f : 7.f * charge);
    // Meter the two emitters together as the actors make contact.
    float exposure = fight.trial == 1 && fight.finisher() ?
        1.f - .8f * Phoenix::ease((fight.finishAge()+23.f)/7) *
                      (1-Phoenix::ease((fight.finishAge()-2.f)/17)) : 1.f;
    params.heroLight = XMVectorSetW(r.player, strength*exposure);
    params.lightParams = XMVectorSet(glarePulse(fight.tick), float(ShadowAtlas::tile), 1.f / (radius * radius),
        fight.trial ? float(fight.trialSlot()+1) : 0.f);
    // The translated player shader applies SPEC_CONSTANT_REVERSE_Z
    // itself. Only the native terrain, boss and effects need the matching
    // projection here. Leave the borrowed player projection unchanged.
    M projection = reverseDepth
                       ? XMMatrixPerspectiveFovRH(XMConvertToRadians(cam.fov),
                                                 g_viewport.width / g_viewport.height, 1800.f, .12f)
                       : r.projection;
    // Translate both world projections once. Player, shadows and effects
    // stay registered in either depth mode. HUD and input use the still view.
    if (!results && !fight.hurt && fight.phase != Phoenix::Phase::Fall)
    {
        const auto offset = fight.contactPulse.offset(fight.tick, g_viewport.width / g_viewport.height);
        if (offset.x != 0.f || offset.y != 0.f)
        {
            const M shift = tr(v(offset.x, offset.y));
            r.projection = r.projection * shift;
            projection = projection * shift;
        }
    }
    params.vp = r.camera * projection;
    params.eye = XMVectorSetW(eye, reverseDepth ? 1.f : 0.f);
    const M clip = XMMatrixTranspose(params.vp);
    const V planes[] = {clip.r[3] + clip.r[0], clip.r[3] - clip.r[0], clip.r[3] + clip.r[1],
                        clip.r[3] - clip.r[1], clip.r[2], clip.r[3] - clip.r[2]};
    const float fire = scene.fire;
    V source = vectorOf(scene.lightOrigin);
    auto submit = [&](RenderVertexBufferView vb, RenderIndexBufferView ib) {
        cmd->setVertexBuffers(0, &vb, 1, &slot);
        cmd->setIndexBuffer(&ib);
        cmd->drawIndexedInstanced(ib.size / 2, 1, 0, 0, 0);
    };
    auto draw = [&](int surface, const Phoenix::Part *part, const S &texture, Mode mode,
                    Phoenix::Color tint, RenderVertexBufferView vb, RenderIndexBufferView ib) {
        if (surface == 0 && texture == "eff_spsonic_tail")
            surface = 4;
        if (surface == 0 && texture == "eff_com_thunder_00")
            surface = 5;
        if (surface == 0 && mode == Mode::Alpha && texture == "eff_com_flash00")
            surface = 6;
        surface = Phoenix::materialPass(surface, texture);
        if (fight.trial && (surface == 2 || surface == 3))
            surface += 19;
        params.shotCurve =
            XMVectorSetW(vectorOf(scene.lightOrigin),
                         surface >= 11 && surface <= 13 ? fight.eyeClosure() : fight.hitFlash * .037f);
        params.obj = surface == 1 ? tr(eye) : XMMatrixIdentity();
        params.tint = XMVectorSet(tint.r, tint.g, tint.b, tint.a);
        params.param = XMVectorSet(float(surface), mode == Mode::Cutout ? 1.f : 0.f, stageTick / 60.f,
                                   bank.texture(texture));
        params.shotTex = part ? XMVectorSet(bank.texture(part->lightmap), bank.texture(part->normal),
                                            bank.texture(part->emission), fire)
                              : v();
        if (surface == 22 && fight.wizard())
        {
            // No new Metal resource slot. The wizard uses a noise sheet
            // instead of a tangent normal and never uses the belly flare.
            params.shotTex = XMVectorSetY(params.shotTex, bank.texture("ny/em_dark01_noise"));
            params.shotTex = XMVectorSetW(params.shotTex, 0.f);
            params.shotCurve = XMVectorSet(float(fight.city.form), texture.find("_stick") != S::npos ? 1.f : 0.f,
                                          0.f, fight.hitFlash * .037f);
        }
        // Negative y designates a NightEnemyCommon noise map. The other
        // surfaces retain their normal maps, including the hammer and armor.
        if (surface==22 && scene.sourceEffects &&
            (texture.starts_with("ap/em_titn_body") || texture.starts_with("ho/em_dark_recb_") ||
             texture.starts_with("dg/em_ptra_body")))
            params.shotTex=XMVectorSetY(params.shotTex,-bank.texture("source/em_dark01_noise"));
        if (surface == 22 && fight.guardian())
        {
            // Duel packs before the gloss-map update can still be loaded.
            auto optionalMap = [&](const char *name) {
                auto it=bank.textures.find(name);
                return it==bank.textures.end()?0.f:float(it->second);
            };
            if (texture=="dg/em_ptra_body01_dif")
            {
                float noise=optionalMap("dg/em_dark01_noise");
                if(noise>0)params.shotTex=XMVectorSetY(params.shotTex,-noise);
            }
            else
            {
                // Reuse the unused fire origin for the material's gloss
                // descriptor and shader variant. Preserve the hit flash.
                int kind=0;
                float gloss=0;
                if (texture=="dg/em_ptra_metal01_dif"){kind=1;gloss=optionalMap("dg/em_ptra_metal01_spe");}
                if (texture=="dg/em_ptra_metal02_dif"){kind=2;gloss=optionalMap("dg/em_ptra_metal02_spe");}
                if (texture=="dg/kami_tra"){kind=3;gloss=optionalMap("dg/kami_spe");}
                if (texture=="dg/em_ptra_glow_dif")kind=4;
                if (kind)
                {
                    params.param=XMVectorSetX(params.param,24.f);
                    params.shotCurve=XMVectorSet(gloss,float(kind),0.f,fight.hitFlash*.037f);
                }
            }
        }
        if (surface == 20)
        {
            if (!bank.resolveCry())
                return;
            auto *image = bank.refraction;
            params.shotTex = XMVectorSet(float(image->descriptorIndex), 1.f / image->width,
                                        1.f / image->height, 0);
        }
        cmd->setPipeline(passes.get(mode));
        SetRootDescriptor(upload.allocate<false>(&params, sizeof(params), 256), 0);
        submit(vb, ib);
    };
    // Upload the animated geometry once. Both light views and the actual
    // scene see the same wing strokes, tower fragments and landing pose.
    // Append the name once, using the display aspect even if rounding made
    // the reduced scene a pixel wider or shorter. Never send these layers
    // through the shadow, bloom or scaled 3D colour passes.
    const size_t worldCount = scene.count;
    if (fight.nameFrame() >= 0 && g_backBuffer && g_backBuffer->width && g_backBuffer->height)
        scene.title(fight.nameFrame(), float(g_backBuffer->width) / g_backBuffer->height,
                    fight.trial, fight.cityTrial);
    bank.batches.resize(worldCount);
    for (size_t i = 0; i < scene.count; ++i)
    {
        auto &b = scene.commands[i];
        if (b.indices.empty())
            continue;
        auto vertexBytes = uint32_t(b.vertices.size() * sizeof(Vertex));
        auto indexBytes = uint32_t(b.indices.size() * 2);
        auto a = upload.allocate(vertexBytes, alignof(Vertex));
        auto *dst = reinterpret_cast<Vertex *>(a.memory);
        for (auto &src : b.vertices)
        {
            auto p = src.p, n = src.normal;
            auto c = src.color;
            // Unlike the static map, loose scenery has no baked atlas.
            // Feed the night pass a small amount of bounced skylight.
            if (b.terrain && fight.trial && b.source && b.texture!="ap/em_dark_titnb_hi")
                *dst++ = {{p.x,p.y,p.z},{n.x,n.y,n.z},{src.u,src.v},{0,0,1,0},{.24f,.28f,.37f,0}};
            else
                *dst++ = {{p.x, p.y, p.z}, {n.x, n.y, n.z}, {src.u, src.v}, {}, {c.r, c.g, c.b, c.a}};
        }
        auto ix = upload.allocate<false>(b.indices.data(), indexBytes, 2);
        Geometry mesh{RenderVertexBufferView(a.buffer->at(a.offset), vertexBytes),
                      RenderIndexBufferView(ix.buffer->at(ix.offset), indexBytes, RenderFormat::R16_UINT)};
        if (i < worldCount)
            bank.batches[i] = mesh;
        else
        {
            assert(b.card);
            StageFrame card{};
            card.obj = card.vp = XMMatrixIdentity();
            // Both compiled shaders multiply material 7 by .60 for the old
            // HDR pass. Restore the atlas RGB on the display, leaving the
            // original keyframed opacity and additive layer coverage intact.
            constexpr float displayGain = 1.f / .60f;
            card.tint = XMVectorSet(b.tint.r * displayGain, b.tint.g * displayGain,
                                    b.tint.b * displayGain, b.tint.a);
            card.param = XMVectorSet(7.f, 0.f, 0.f, bank.texture(b.texture));
            bank.title.push_back({mesh, upload.allocate<false>(&card, sizeof(card), 256),
                                  b.mode == Mode::Glow ? passes.titleGlow.get() : passes.titleAlpha.get()});
            bank.clipTitle = fight.trial != 0;
        }
    }
    // Use the Perfect Dark Gaia silhouette mesh with the very same matrices
    // as the guest player. Do not modify the previous-pose trail buffers.
    bank.actor.clear();
    if (actor)
    {
        auto &rig = current->sonic;
        M bones[256];
        for (int i = 0; i < rig.N; ++i)
            bones[i] = rig.inv[i] * rig.world[i];
        for (size_t j = 0; j < current->playerShape.size(); ++j)
        {
            const auto &vertices = current->playerShape[j];
            const auto &indices = current->playerMask[j].ib;
            const auto bytes = uint32_t(vertices.size() * sizeof(Vertex));
            auto a = upload.allocate(bytes, alignof(Vertex));
            auto *dst = reinterpret_cast<Vertex *>(a.memory);
            for (auto &vtx : vertices)
            {
                const float ids[] = {vtx.ids.x, vtx.ids.y, vtx.ids.z, vtx.ids.w};
                const float weights[] = {vtx.w.x, vtx.w.y, vtx.w.z, vtx.w.w};
                V p = XMLoadFloat3(&vtx.p), point = v();
                for (int k = 0; k < 4; ++k)
                    if (weights[k] > 0 && unsigned(ids[k]) < unsigned(rig.N))
                        point += XMVector3TransformCoord(p, bones[int(ids[k])]) * weights[k];
                *dst = {};
                XMStoreFloat3(&dst->p, point);
                ++dst;
            }
            auto ix = upload.allocate<false>(indices.data(), indices.size() * 2, 2);
            bank.actor.push_back({RenderVertexBufferView(a.buffer->at(a.offset), bytes),
                                  RenderIndexBufferView(ix.buffer->at(ix.offset), indices.size() * 2,
                                                        RenderFormat::R16_UINT)});
        }
    }
    beginScene();
    bank.shadows.begin();
    // Both shadow views use world-space positions. Their caster shader
    // only needs a new constant buffer when the light or alpha mask changes.
    cmd->setPipeline(passes.caster.get());
    params.shotCurve = source;
    for (int light = 0; light < 2; ++light)
    {
        const S *lastMask = nullptr;
        bool bound = false;
        auto cast = [&](const S *mask, RenderVertexBufferView vb, RenderIndexBufferView ib) {
            if (!bound || lastMask != mask)
            {
                params.param = XMVectorSet(16.f + light, mask ? 1.f : 0.f, 0.f,
                                           mask ? bank.texture(*mask) : 0.f);
                SetRootDescriptor(upload.allocate<false>(&params, sizeof(params), 256), 0);
                lastMask = mask;
                bound = true;
            }
            submit(vb, ib);
        };
        const int size = ShadowAtlas::tile;
        cmd->setViewports(RenderViewport(light * size, 0, size, size));
        cmd->setScissors(RenderRect(light * size, 0, (light + 1) * size, size));
        for (auto &strip : terrain.strips)
        {
            auto *part = strip.source;
            if (strip.sky || part->slot == 1 || !(light ? strip.inFlame(source) : strip.moonCaster))
                continue;
            cast(part->slot == 2 ? &part->texture : nullptr, strip.vertices, strip.indices);
        }
        for (size_t i = 0; i < worldCount; ++i)
        {
            const auto &b = scene.commands[i];
            // The Phoenix emits the local light. Its body would otherwise
            // block every ray from the fire sockets inside the mesh.
            if (b.indices.empty() || !b.source || (light && !b.terrain) ||
                b.mode == Mode::Alpha || b.mode == Mode::Glow)
                continue;
            const auto &mesh = bank.batches[i];
            cast(b.mode == Mode::Cutout ? &b.texture : nullptr, mesh.vb, mesh.ib);
        }
        for (auto &mesh : bank.actor)
            cast(nullptr, mesh.vb, mesh.ib);
    }
    bank.shadows.end();
    params.eye = XMVectorSetW(eye, (reverseDepth ? 1.f : -1.f) * float(bank.shadows.index + 1));
    for (int phase = 0; phase < 2; phase++)
    {
        for (auto &strip : terrain.strips)
        {
            auto *part = strip.source;
            const auto mode = strip.sky || part->slot == 1 ? Mode::Alpha
                              : part->slot == 2            ? Mode::Cutout
                                                           : Mode::Solid;
            if ((!strip.sky && mode == Mode::Alpha) != bool(phase) || (!strip.sky && !strip.inView(planes)))
                continue;
            draw(strip.sky ? 1 : 2, part, part->texture, mode, {}, strip.vertices, strip.indices);
        }
        // Valley fog and waterfalls are transparent and do not write
        // depth. Resolve them before the echo planes so distant fog cannot
        // punch blue holes in Sonic's afterimages between bamboo stalks.
        if (phase && actor)
        {
            current->f.vp = params.vp;
            current->f.eye = eye;
            current->stageEffect = passes.boost.get();
            current->stageAlpha = passes.echo.get();
            if (!results)
                drawMoves(*current, motion, fight, orientation, eye, vectorOf(cam.forward), r.camera);
            current->stageEffect = current->stageAlpha = nullptr;
        }
        for (size_t i = 0; i < worldCount; i++)
        {
            auto &b = scene.commands[i];
            if ((b.mode == Mode::Alpha || b.mode == Mode::Glow) != bool(phase) || b.indices.empty())
                continue;
            const auto &mesh = bank.batches[i];
            draw(b.refract  ? 20
                 : b.terrain  ? 2
                 : b.source ? 3
                            : 0,
                 b.source, b.texture, b.mode, b.tint, mesh.vb, mesh.ib);
        }
        if (!phase && actor)
        {
            drawPlayer(fight);
            beginScene();
        }
    }
}
} // namespace PhoenixArcade

void BeginArcadeStage()
{
    // Frame upload addresses expire even if a movie or load skipped the HUD.
    if (PhoenixArcade::resources)
        PhoenixArcade::resources->title.clear();
    // No new visible skin this frame means there is no owner for a glow.
    resultsAura.beginFrame();
#if defined(_WIN32)
    if (PhoenixRoute::awaitingScene && !PhoenixArcade::active)
        PhoenixArcade::stageLoad();
#endif
    if (!PhoenixArcade::visible())
        return;
    PhoenixArcade::pendingWorld = composited = false;
    PhoenixArcade::prepareAssets();
}
void FinishArcadeStage()
{
    if (!PhoenixArcade::pendingWorld)
        return;
    PhoenixArcade::pendingWorld = false;
    if (!PhoenixArcade::visible() || composited || !PhoenixArcade::ready || PhoenixArcade::renderError ||
        !g_swapChainValid || !PhoenixArcade::stageTarget())
        return;
    try
    {
        PhoenixArcade::drawWorld();
        composited = true;
        PhoenixRoute::awaitingScene = false;
    }
    catch (const exception &e)
    {
        LOGFN("Phoenix scene error: {}", e.what());
        PhoenixArcade::renderError = true;
    }
    current->stageEffect = current->stageAlpha = nullptr;
    g_dirtyStates = DirtyStates(true);
}
