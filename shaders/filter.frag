#version 460 core

in vec2 textureCoordinate;
uniform sampler2D sourceTexture;
uniform int filterType;
layout(location = 0) out vec4 outputColor;

void main() {
    const vec4 sourceColor = texture(sourceTexture, textureCoordinate);
    if (filterType == 0) {
        const float luminance = dot(sourceColor.rgb, vec3(0.299, 0.587, 0.114));
        const float gray = floor(luminance * 255.0 + 0.5) / 255.0;
        outputColor = vec4(gray, gray, gray, sourceColor.a);
    } else {
        outputColor = vec4(vec3(1.0) - sourceColor.rgb, sourceColor.a);
    }
}
