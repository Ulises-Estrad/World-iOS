#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

namespace SuperMuzzle
{
// The mouth and both cheeks share one SuperSonicRoot strip. The bare cheek
// is on +X. Keep its original UVs and tangent frame on both sides of the
// centre plane. Palette entry zero is MouthReference, not a lip or jaw bone.
struct Vertex
{
    float a[24]; // position, normal, tangent, bitangent, four UV pairs, colour
    uint32_t joints = 0x00ffffff, weights = 0xff000000;
};
static_assert(sizeof(Vertex) == 104);
inline constexpr unsigned vertexCount = 679, indexCount = 1501;

struct Mesh
{
    std::vector<Vertex> vertices;
    std::vector<uint16_t> indices;
};

inline Mesh mirroredCheek(std::span<const Vertex> input, std::span<const uint16_t> strip)
{
    Mesh out;
    if (input.empty() || input.size() > vertexCount || strip.size() > indexCount)
        return out;
    // Keep both versions of a vertex adjacent so reflecting a triangle needs
    // only index offsets and winding reversal. Reuse the shared strip vertices.
    std::array<uint16_t, vertexCount> pairs{};
    auto pair = [&](Vertex v) -> uint16_t {
        v.joints = 0x00ffffff;
        v.weights = 0xff000000;
        v.a[3] *= std::min(1.f, v.a[0] / .014f);
        const float norm = std::sqrt(v.a[3]*v.a[3] + v.a[4]*v.a[4] + v.a[5]*v.a[5]);
        if (norm > .00001f)
            for (int k=3; k<6; ++k) v.a[k] /= norm;
        const auto id = uint16_t(out.vertices.size());
        out.vertices.push_back(v);
        for (int k=0; k<12; k+=3) v.a[k] = -v.a[k];
        out.vertices.push_back(v);
        return id;
    };
    size_t start=0;
    for (size_t i=0; i<strip.size(); ++i)
    {
        if (strip[i]==0xffff) { start=i+1; continue; }
        if (strip[i]>=input.size()) return {};
        if (i<start+2) continue;
        uint16_t tri[3]={strip[i-2], strip[i-1], strip[i]};
        if (tri[0]==tri[1] || tri[1]==tri[2] || tri[0]==tri[2]) continue;
        if ((i-start)&1) std::swap(tri[0],tri[1]);
        uint16_t poly[4];
        int count=0;
        for (int j=0; j<3; ++j)
        {
            const auto id=tri[j];
            const auto &p=input[id], &q=input[tri[(j+1)%3]];
            if (p.a[0]>=0)
            {
                if (!pairs[id]) pairs[id]=pair(p)+1;
                poly[count++]=pairs[id]-1;
            }
            if (p.a[0]*q.a[0]<0)
            {
                // Compute both sides of each shared edge in the same order.
                const auto &r=p.a[0]>0 ? p:q, &s=p.a[0]>0 ? q:p;
                const float t=r.a[0]/(r.a[0]-s.a[0]);
                Vertex centre{};
                for (int k=1; k<24; ++k) centre.a[k]=r.a[k]+(s.a[k]-r.a[k])*t;
                poly[count++]=pair(centre);
            }
        }
        for (int k=2; k<count; ++k)
        {
            const uint16_t a=poly[0], b=poly[k-1], c=poly[k];
            out.indices.insert(out.indices.end(),{a,b,c,0xffff,uint16_t(a+1),uint16_t(c+1),uint16_t(b+1),0xffff});
        }
    }
    return out;
}
} // namespace SuperMuzzle
