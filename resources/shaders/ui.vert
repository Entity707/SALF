#version 460

// TRIANGLE_STRIP topology.
layout(constant_id = 0) const bool CONVERT_TO_LINEAR = false;


struct Element2D {
    float pos[2];
    float size[2];
    float uvMin[2];
    float uvMax[2];
    uint color;
    uint borderColor;
    uint borderWidthFlags;
};

layout(std430, set = 0, binding = 0) readonly buffer Elements {
    Element2D elements[];
};

layout(push_constant) uniform PC {
    vec2 ndcPerUnit;
    vec2 atlasTexels;
    float sdfSpread;
} pc;

layout(location = 0) out vec2 outLocal;
layout(location = 1) flat out vec2 outHalf;
layout(location = 2) out vec2 outUV;
layout(location = 3) flat out vec4 outFill;
layout(location = 4) flat out vec4 outBorder;
layout(location = 5) flat out float outBorderWidth;
layout(location = 6) flat out uint outFlags;
layout(location = 7) flat out float outSdPerUnit;

const uint FLAG_TEXT = 2u;
const uint FLAG_ICON = 4u;

vec3 srgbToLinear(vec3 c) {
    return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), greaterThan(c, vec3(0.04045)));
}

vec4 unpackPremul(uint c) {
    vec4 v = vec4(float((c >> 24) & 0xFFu),
            float((c >> 16) & 0xFFu),
            float((c >> 8) & 0xFFu),
            float(c & 0xFFu)) * (1.0 / 255.0);
    if (CONVERT_TO_LINEAR) v.rgb = srgbToLinear(v.rgb);
    return vec4(v.rgb * v.a, v.a);
}

void main() {
    Element2D e = elements[gl_InstanceIndex];

    vec2 pos = vec2(e.pos[0], e.pos[1]);
    vec2 size = vec2(e.size[0], e.size[1]);
    uint flags = e.borderWidthFlags >> 16;
    vec2 corner = vec2(float(gl_VertexIndex & 1), float(gl_VertexIndex >> 1));
    float pad = ((flags & (FLAG_TEXT | FLAG_ICON)) != 0u) ? 0.0 : 1.0;
    vec2 halfSize = size * 0.5;
    vec2 local = (corner * 2.0 - 1.0) * (halfSize + pad);
    vec2 center = pos + halfSize;
    gl_Position = vec4((center + local) * pc.ndcPerUnit - 1.0, 0.0, 1.0);
    vec2 uvSize = abs(vec2(e.uvMax[0] - e.uvMin[0], e.uvMax[1] - e.uvMin[1]));
    vec2 texelsPerUnit = uvSize * pc.atlasTexels / max(size, vec2(1e-4));
    float sdPerUnit = 0.5 * (texelsPerUnit.x + texelsPerUnit.y) / (2.0 * pc.sdfSpread);

    outLocal = local;
    outHalf = halfSize;
    outUV = mix(vec2(e.uvMin[0], e.uvMin[1]), vec2(e.uvMax[0], e.uvMax[1]), corner);
    outFill = unpackPremul(e.color);
    outBorder = unpackPremul(e.borderColor);
    outBorderWidth = float(e.borderWidthFlags & 0xFFFFu);
    outFlags = flags;
    outSdPerUnit = sdPerUnit;
}