#include "fast/renderer3ds/pica_gl_shader_dialect.h"

#include <gtest/gtest.h>

#include <string>

namespace Fast::Renderer3ds {
namespace {

TEST(PicaGlShaderDialect, RewritesCanonicalDescriptorAndDepthConventions) {
    const std::string canonical =
        "#version 450\n"
        "layout(location=0) in vec4 pica_input;\n"
        "layout(set=0,binding=0,std140) uniform PicaVertexUniforms { "
        "vec4 f[96]; } uniforms;\n"
        "void main() {\n"
        "vec4 pica_position = pica_input;\n"
        "gl_Position = vec4(pica_position.x, pica_position.y, "
        "-pica_position.z, pica_position.w);\n"
        "}\n";
    std::string translated;
    std::string error;

    ASSERT_TRUE(TranslatePicaShaderToOpenGl43(
        canonical, translated, &error)) << error;
    EXPECT_TRUE(translated.starts_with("#version 430\n"));
    EXPECT_EQ(translated.find("set="), std::string::npos);
    EXPECT_NE(translated.find("layout(binding=0, std140)"),
              std::string::npos);
    EXPECT_NE(translated.find(
                  "-2.0 * pica_position.z - pica_position.w"),
              std::string::npos);
}

TEST(PicaGlShaderDialect, AcceptsCombinedSamplersAndSpacedSetZero) {
    const std::string canonical =
        "#version 450\n"
        "layout(set = 0, binding = 2) uniform sampler2D pica_texture1;\n"
        "layout(location = 0) out vec4 pica_color;\n"
        "void main() { pica_color = texture(pica_texture1, vec2(0)); }\n";
    std::string translated;
    std::string error;

    ASSERT_TRUE(TranslatePicaShaderToOpenGl43(
        canonical, translated, &error)) << error;
    EXPECT_NE(translated.find("layout(binding = 2) uniform sampler2D"),
              std::string::npos);
}

TEST(PicaGlShaderDialect, RejectsNonzeroSetsAndVulkanOnlyResources) {
    std::string translated;
    std::string error;
    EXPECT_FALSE(TranslatePicaShaderToOpenGl43(
        "#version 450\nlayout(set=1,binding=0) uniform sampler2D t;\n",
        translated, &error));
    EXPECT_FALSE(error.empty());

    EXPECT_FALSE(TranslatePicaShaderToOpenGl43(
        "#version 450\nlayout(push_constant) uniform State { int x; } s;\n",
        translated, &error));
    EXPECT_FALSE(TranslatePicaShaderToOpenGl43(
        "#version 450\nlayout(set=0,binding=0) uniform texture2D t;\n",
        translated, &error));
}

TEST(PicaGlShaderDialect, EsOffsetLookupAvoidsAdrenoIntegerConditionalBug) {
    const std::string canonical =
        "#version 450\n"
        "layout(set=0,binding=0,std140) uniform PicaVertexUniforms { vec4 f[96]; } uniforms;\n"
        "vec4 get_offset_register(int base_index, int offset) {\n"
        "int fixed_offset = offset >= -128 && offset <= 127 ? offset : 0;\n"
        "uint index = uint((base_index + fixed_offset) & 0x7F);\n"
        "return index < 96u ? uniforms.f[index] : vec4(1.0);\n}\n";
    std::string translated;
    std::string error;
    ASSERT_TRUE(TranslatePicaShaderToOpenGlEs300(canonical, true, translated, &error)) << error;
    EXPECT_NE(translated.find("if (offset < -128 || offset > 127) fixed_offset = 0;"), std::string::npos);
    EXPECT_EQ(translated.find("? offset : 0"), std::string::npos);
    EXPECT_NE(translated.find("uniforms.f[index]"), std::string::npos);
    ASSERT_TRUE(TranslatePicaShaderToOpenGl43(canonical, translated, &error)) << error;
    EXPECT_NE(translated.find("? offset : 0"), std::string::npos);
}

TEST(PicaGlShaderDialect, EsCombinerUsesMultiplyAddWithoutFmaBuiltin) {
    const std::string canonical =
        "#version 450\nlayout(location=0) out vec4 color;\n"
        "void main() { color=vec4(fma(vec3(0.5),vec3(0.25),vec3(0.125)),fma(0.5,0.25,0.125)); }\n";
    std::string translated;
    std::string error;
    ASSERT_TRUE(TranslatePicaShaderToOpenGlEs300(canonical, false, translated, &error)) << error;
    EXPECT_NE(translated.find("vec3 nebby_fma(vec3 a, vec3 b, vec3 c)"), std::string::npos);
    EXPECT_NE(translated.find("vec4(nebby_fma(vec3"), std::string::npos);
    EXPECT_NE(translated.find(",nebby_fma(0.5"), std::string::npos);
    ASSERT_TRUE(TranslatePicaShaderToOpenGl43(canonical, translated, &error)) << error;
    EXPECT_EQ(translated.find("nebby_fma"), std::string::npos);
    EXPECT_NE(translated.find("vec4(fma(vec3"), std::string::npos);
}

} // namespace
} // namespace Fast::Renderer3ds
