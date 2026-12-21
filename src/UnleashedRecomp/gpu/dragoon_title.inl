// BossCommon's 04_Anim on its original 1280 x 720 canvas.
struct Title
{
    struct Frame { float x,y,w,h,alpha; };
    struct Layer
    {
        Mesh shape;
        vector<Frame> frames;
        bool additive=false;
    };
    Layer layers[10];

    void read(View &g,File &file)
    {
        static_assert(sizeof(Frame)==20);
        for (auto &part:layers)
        {
            const int texture=file.n();
            part.additive=file.n()!=0;
            if (texture>1) throw runtime_error("Invalid title atlas");
            auto uv=file.many<float>(4);
            g.bill(part.shape,texture ? "ed/mat_boss_en_001" : "ed/mat_result_comon_001");
            for (auto &vertex:part.shape.front().vb)
            {
                vertex.uv.x=vertex.uv.x ? uv[2] : uv[0];
                vertex.uv.y=vertex.uv.y ? uv[3] : uv[1];
            }
            part.frames=file.many<Frame>(Fight::StartMotion+1);
        }
    }

    void draw(View &g,int tick)
    {
        if (tick<0 || tick>Fight::StartMotion || g.width<=0 || g.height<=0) return;
        const M saved=g.f.vp;
        g.f.vp=XMMatrixIdentity();
        const float scale=min(g.width/1280.f,g.height/720.f);
        const float sx=scale*1280.f/g.width, sy=scale*720.f/g.height;
        // Some 04_Anim highlight quads park just outside the 720p
        // canvas. An ultrawide back buffer exposes their leading corners.
        const int dx = max(0,int(ceilf((g.width-1280*scale)*.5f)));
        const int dy = max(0,int(ceilf((g.height-720*scale)*.5f)));
        auto &cmd = g_commandLists[g_frame];
        cmd->setScissors(RenderRect(dx,dy,g.width-dx,g.height-dy));
        for (auto &part:layers)
        {
            const auto &sample=part.frames[tick];
            if (sample.alpha<=0 || sample.h<=0) continue;
            const M quad=XMMatrixScaling(sample.w*sx,sample.h*sy,1)*
                tr(v((2*sample.x-1)*sx,(1-2*sample.y)*sy,.001f));
            g.draw(part.shape,quad,part.additive ? 7 : 27,rgba(1,1,1,sample.alpha));
        }
        cmd->setScissors(RenderRect(0,0,g.width,g.height));
        g.f.vp=saved;
    }
};
