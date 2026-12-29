// Test of the cube lookup rewrite (gfx/deko/glsl_convert.cpp, cube_directions): it must replace the face transform the
// R600 makes, and leave every text alone that is not exactly that transform.
//     g++ -std=c++20 -I runtime/src/gfx/deko runtime/tools/cube_direction_test.cpp runtime/src/gfx/deko/glsl_convert.cpp && ./a.out
#include <cstdio>
#include <string>

#include "glsl_convert.h"

static std::string shader(const std::string& offset, const std::string& between, const std::string& face = "R1f.z") {
    return "#version 420\nlayout(location = 0) out vec4 passPixelColor0;\nvoid main()\n{\nvec3 cubeMapSTM;\nint cubeMapFaceId;\n"
           "redcCUBE(vec4(R3f.z,R3f.z,R3f.x,R3f.y),vec4(R3f.y,R3f.x,R3f.z,R3f.z),cubeMapSTM,cubeMapFaceId);\n"
           "R2f.x = cubeMapSTM.x;\nR2f.y = cubeMapSTM.y;\nR2f.z = cubeMapSTM.z;\nR2f.w = float(cubeMapFaceId);\n"
           "PS1f = 1.0 / abs(R2f.z);\nR4f.x = R2f.y * PS1f + " + offset + ";\nR4f.y = mul_nonIEEE(R2f.x,PS1f) + 1.5;\n"
           "R1f.x = R4f.x;\nR1f.y = R4f.y;\nR1f.z = R2f.w;\n" + between +
           "R1f.xyzw = (textureLod(textureUnitPS0, vec4(redcCUBEReverse(R1f.xy,int(" + face + ")),0.0),0.0).xyzw);\n}\n";
}

int main() {
    const struct { const char* what; std::string text; bool rewritten; } cases[] = {
        {"the transform", shader("1.5", ""), true},
        {"another offset", shader("1.25", ""), false},
        {"a coordinate changed after it", shader("1.5", "R1f.y = R5f.y;\n"), false},
        {"the register written as a whole", shader("1.5", "R1f.xyzw = R5f.xyzw;\n"), false},
        {"another face", shader("1.5", "", "R5f.z"), false},
        {"a branch between", shader("1.5", "if (predResult) {\nR1f.x = R5f.x;\n}\n"), false},
        {"a line this does not read", shader("1.5", "if (predResult) R1f.x = 0.0;\n"), false},
    };
    int failed = 0;
    for (const auto& c : cases) {
        gfxdk::ConvertedBindings b;
        const std::string out = gfxdk::glsl_to_deko(c.text, false, &b);
        const bool direction = out.find("vec4(cubeDirection,") != std::string::npos;
        const bool ok = !out.empty() && direction == c.rewritten && direction == (out.find("redcCUBEReverse(R1f") == std::string::npos);
        printf("%s: %s %s\n", ok ? "ok" : "FAILED", c.what, b.error.c_str());
        failed += !ok;
    }
    return failed != 0;
}
