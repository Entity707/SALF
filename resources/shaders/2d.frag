#version 460

layout(constant_id = 0) const bool CONVERT_TO_LINEAR = false;

layout(location = 0) in vec2 inLocal;
layout(location = 1) flat in vec2 inHalf;
layout(location = 2) in vec2 inUV;
layout(location = 3) flat in vec4 inFill;
layout(location = 4) flat in vec4 inBorder;
layout(location = 5) flat in float inBorderWidth;
layout(location = 6) flat in uint inFlags;
layout(location = 7) flat in float inSdPerUnit;
layout(set = 0, binding = 1) uniform sampler2D uAtlas;
layout(location = 0) out vec4 outColor;

const uint FLAG_CIRCLE = 1u;
const uint FLAG_TEXT = 2u;
const uint FLAG_ICON = 4u;

vec3 srgbToLinear(vec3 c) {
    return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), greaterThan(c, vec3(0.04045)));
}

void main() {
    if ((inFlags & FLAG_TEXT) != 0u) {
        float sd = texture(uAtlas, inUV).r;
        float w = max(fwidth(sd) * 0.5, 1e-4);
        float fillA = smoothstep(0.5 - w, 0.5 + w, sd);
        if (inBorderWidth > 0.0) {
            float bsd = min(inBorderWidth * inSdPerUnit, 0.5);
            float outerA = smoothstep(0.5 - bsd - w, 0.5 - bsd + w, sd);
            outColor = mix(inBorder, inFill, fillA) * outerA;
        } else {
            outColor = inFill * fillA;
        }
        return;
    }

    if ((inFlags & FLAG_ICON) != 0u) {
        vec4 t = texture(uAtlas, inUV);
        if (CONVERT_TO_LINEAR) t.rgb = srgbToLinear(t.rgb);
        outColor = vec4(t.rgb * t.a, t.a) * inFill;
        return;
    }

    float d;
    if ((inFlags & FLAG_CIRCLE) != 0u) {
        d = (length(inLocal / inHalf) - 1.0) * min(inHalf.x, inHalf.y);
    } else {
        vec2 q = abs(inLocal) - inHalf;
        d = max(q.x, q.y);
    }

    float aa = max(fwidth(d), 1e-4);
    float outer = clamp(0.5 - d / aa, 0.0, 1.0);
    vec4 col = inFill;
    if (inBorderWidth > 0.0) {
        float inner = clamp(0.5 - (d + inBorderWidth) / aa, 0.0, 1.0);
        col = mix(inBorder, col, inner);
    }

    outColor = col * outer;
}