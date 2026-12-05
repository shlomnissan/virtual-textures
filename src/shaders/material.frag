#include "vglx/pbr_material.frag"

uniform usampler2D u_PageTable;
uniform sampler2D u_ColorAtlas;
uniform sampler2D u_NormalAtlas;
uniform sampler2D u_OrmAtlas;
uniform int u_MaxMip;
uniform vec2 u_PageSize;
uniform vec2 u_Border;

void main() {
    ivec2 grid = textureSize(u_PageTable, 0);
    vec2 texel = v_TexCoords * vec2(grid) * u_PageSize;
    vec2 dx = dFdx(texel);
    vec2 dy = dFdy(texel);
    float footprint = max(dot(dx, dx), dot(dy, dy));
    int mip = int(clamp(0.5 * log2(max(footprint, 1e-8)), 0.0, float(u_MaxMip)));
    for (; mip <= u_MaxMip; ++mip) {
        ivec2 mipGrid = textureSize(u_PageTable, mip);
        vec2 p = clamp(v_TexCoords, 0.0, 1.0) * vec2(mipGrid);
        ivec2 tile = min(ivec2(floor(p)), mipGrid - 1);
        ivec2 cell = ivec2(tile.x, mipGrid.y - 1 - tile.y);
        uint entry = texelFetch(u_PageTable, cell, mip).r;
        if ((entry & 1u) == 0u) continue;

        vec2 slot = vec2((entry >> 1) & 255u, (entry >> 9) & 255u);
        vec2 origin = slot * (u_PageSize + 2.0 * u_Border) + u_Border;
        vec2 physicalUV = (origin + (p - vec2(tile)) * u_PageSize) / vec2(textureSize(u_ColorAtlas, 0));
        shadeSurface(textureLod(u_ColorAtlas, physicalUV, 0.0),
                     textureLod(u_NormalAtlas, physicalUV, 0.0),
                     textureLod(u_OrmAtlas, physicalUV, 0.0));
        return;
    }
    discard;
}
