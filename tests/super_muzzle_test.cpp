#ifdef NDEBUG
#undef NDEBUG
#endif
#include "super_muzzle.h"
#include <cassert>

using namespace SuperMuzzle;
int main()
{
    // The triangle crosses the centre. Clipping should yield a quad on
    // each side and the first half's normals and texture coordinates.
    std::array<Vertex, 4> v{};
    for (auto &p : v) { p.a[4]=1; p.joints=42; p.weights=0x80800000; }
    v[0].a[0]=-1;
    v[1].a[0]=v[2].a[0]=1;
    v[2].a[1]=1;
    v[3].a[0]=-1;
    v[3].a[1]=1;
    v[1].a[12]=v[2].a[12]=1.f;
    constexpr uint16_t triangle[]{0,1,2};
    auto mesh=mirroredCheek(v,triangle);
    assert(mesh.indices.size()==16 && mesh.vertices.size()==8);
    unsigned seams=0;
    for (size_t i=0; i<mesh.vertices.size(); i+=2)
    {
        auto &a=mesh.vertices[i], &b=mesh.vertices[i+1];
        assert(a.a[0]>=0 && b.a[0]==-a.a[0]);
        assert(a.joints==0x00ffffff && b.weights==0xff000000);
        assert(a.a[12]==b.a[12] && b.a[4]==1);
        if (!a.a[0]) { assert(a.a[12]==.5f && b.a[3]==0); ++seams; }
    }
    assert(seams==2);
    constexpr uint16_t strip[]{0,1,2,3,0xffff,2,1,0};
    assert(mirroredCheek(v,strip).indices.size()==48);
    constexpr uint16_t malformed[]{1,2,8};
    assert(mirroredCheek(v,malformed).indices.empty());
    constexpr uint16_t empty[]{0,1,1,0xffff,3};
    assert(mirroredCheek(v,empty).vertices.empty());
}
