#include "glsl_convert.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>

namespace gfxdk {
void ConvertedBindings::clear() {
    memset(ubo, -1, sizeof ubo);
    memset(sampler, -1, sizeof sampler);
    uboCount = samplerCount = 0;
    ufBlockSlot = ufBlockVkBinding = -1;
    negatedY = false;
    error.clear();
}

namespace {
// a line without its end (\n, and the \r before it in Cemu's \r\n) or the blanks around it
std::string trimmed(const std::string& line) {
    size_t end = line.size();
    while (end && line[end - 1] && strchr("\r\n \t", line[end - 1])) end--;
    size_t begin = 0;
    while (begin < end && (line[begin] == ' ' || line[begin] == '\t')) begin++;
    return line.substr(begin, end - begin);
}
bool starts_with(const std::string& s, const char* prefix) { return s.compare(0, strlen(prefix), prefix) == 0; }

// a small cursor over "(a, b, c)" / "(set = N, binding = M)" with any blanks between the tokens
struct Scan {
    const std::string& s;
    size_t i;
    void blanks() {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) i++;
    }
    bool lit(const char* text) {
        blanks();
        size_t n = strlen(text);
        if (s.compare(i, n, text) != 0) return false;
        i += n;
        return true;
    }
    bool num(int* v) {
        blanks();
        if (i >= s.size() || s[i] < '0' || s[i] > '9') return false;
        int n = 0;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9' && n < 100000) n = n * 10 + (s[i++] - '0');
        *v = n;
        return true;
    }
};

struct Converter {
    bool vertex;
    ConvertedBindings* out;
    int set = -1;  // the stage's Vulkan descriptor set (Cemu: 0 vertex, 1 pixel)

    bool fail(const std::string& why) {
        if (out->error.empty()) out->error = why;
        return false;
    }
    bool check_set(int s) {
        if (set < 0) set = s;
        return s == set || fail("bindings in two descriptor sets (" + std::to_string(set) + " and " +
                                std::to_string(s) + ")");
    }
    // the deko3d slot for Vulkan binding vk of a UBO or a sampler, given in order of appearance
    bool slot(bool ubo, int vk, int* result) {
        if (vk >= kMaxVkBinding) return fail("Vulkan binding " + std::to_string(vk) + " out of range");
        int8_t* map = ubo ? out->ubo : out->sampler;
        if ((ubo ? out->sampler : out->ubo)[vk] >= 0)
            return fail("Vulkan binding " + std::to_string(vk) + " used by a UBO and a sampler");
        if (map[vk] < 0) {
            int& count = ubo ? out->uboCount : out->samplerCount;
            if (count >= (ubo ? kMaxUniformBuffers : kMaxSamplers))
                return fail(std::string("more than ") +
                            std::to_string(ubo ? kMaxUniformBuffers : kMaxSamplers) +
                            (ubo ? " uniform buffers" : " samplers"));
            map[vk] = (int8_t)count++;
        }
        *result = map[vk];
        return true;
    }
    // UNIFORM_BUFFER_LAYOUT(gl, set, vk) / TEXTURE_LAYOUT(gl, set, vk) -> layout(binding = slot[, std140])
    bool expand_macro(std::string& line, const char* name, bool ubo) {
        size_t at;
        while ((at = line.find(name)) != std::string::npos) {
            Scan sc{line, at + strlen(name)};
            int gl, s, vk, dk;
            if (!(sc.lit("(") && sc.num(&gl) && sc.lit(",") && sc.num(&s) && sc.lit(",") && sc.num(&vk) &&
                  sc.lit(")")))
                return fail(std::string("unexpected ") + name + " use: " + trimmed(line));
            if (!check_set(s) || !slot(ubo, vk, &dk)) return false;
            line.replace(at, sc.i - at,
                         "layout(binding = " + std::to_string(dk) + (ubo ? ", std140)" : ")"));
        }
        return true;
    }
    // the Vulkan branch's "layout(set = N, binding = M) uniform ufBlock" (the loose uniforms' UBO)
    bool expand_set_layout(std::string& line) {
        for (size_t at = line.find("layout("); at != std::string::npos; at = line.find("layout(", at + 1)) {
            Scan sc{line, at + 7};
            if (!(sc.lit("set") && sc.lit("="))) continue;
            int s, vk, dk;
            if (!(sc.num(&s) && sc.lit(",") && sc.lit("binding") && sc.lit("=") && sc.num(&vk) && sc.lit(")")))
                return fail("unexpected 'set =': " + trimmed(line));
            size_t end = sc.i;
            if (!(sc.lit("uniform") && sc.lit("ufBlock")))
                return fail("a 'set =' layout that is not the ufBlock: " + trimmed(line));
            if (out->ufBlockSlot >= 0) return fail("two ufBlock declarations");
            if (!check_set(s) || !slot(true, vk, &dk)) return false;
            out->ufBlockSlot = dk;
            out->ufBlockVkBinding = vk;
            line.replace(at, end - at, "layout(binding = " + std::to_string(dk) + ", std140)");
        }
        return true;
    }

    std::string run(const std::string& src) {
        enum { Outside, VulkanBranch, OtherBranch } branch = Outside;
        int foreignDepth = 0;  // #if blocks of the shader's own (none in Cemu's output today): passed through
        bool version = false, crlf = src.find("\r\n") != std::string::npos;
        std::string res;
        res.reserve(src.size() + 64);
        size_t pos = 0;
        while (pos < src.size()) {
            size_t nl = src.find('\n', pos);
            size_t next = nl == std::string::npos ? src.size() : nl + 1;
            std::string line = src.substr(pos, next - pos);
            pos = next;
            const std::string t = trimmed(line);
            if (!t.empty() && t[0] == '#') {
                if (t == "#ifdef VULKAN") {
                    if (branch != Outside || foreignDepth) { fail("nested #ifdef VULKAN"); return {}; }
                    branch = VulkanBranch;
                    continue;
                }
                if (branch != Outside) {
                    if (t == "#else" && branch == VulkanBranch) {
                        branch = OtherBranch;
                        continue;
                    }
                    if (t == "#endif") {
                        branch = Outside;
                        continue;
                    }
                    if (starts_with(t, "#if") || starts_with(t, "#el")) {
                        fail("conditional inside an #ifdef VULKAN block: " + t);
                        return {};
                    }
                } else if (starts_with(t, "#if")) {
                    if (t.find("VULKAN") != std::string::npos) { fail("unexpected condition: " + t); return {}; }
                    foreignDepth++;
                } else if (t == "#endif") {
                    if (!foreignDepth) { fail("#endif without #if"); return {}; }
                    foreignDepth--;
                }
            }
            if (branch == OtherBranch) continue;
            if (branch == VulkanBranch) {
                // the Vulkan built-in names (uam's GL frontend knows gl_VertexID/gl_InstanceID) and the
                // layout macros, expanded below with deko3d slots
                if (t == "#define gl_VertexID gl_VertexIndex" || t == "#define gl_InstanceID gl_InstanceIndex" ||
                    starts_with(t, "#define UNIFORM_BUFFER_LAYOUT(") || starts_with(t, "#define TEXTURE_LAYOUT("))
                    continue;
                // deko3d's clip-space y points up (dk.h): the position is given y-down as in Vulkan, negated
                if (starts_with(t, "#define SET_POSITION(")) {
                    if (t.find("gl_Position.y") != std::string::npos) { fail("unexpected SET_POSITION: " + t); return {}; }
                    line.insert(line.find_last_not_of("\r\n") + 1, kNegateY);
                    out->negatedY = true;
                }
            }
            if (starts_with(t, "#version")) {
                if (version) { fail("two #version lines"); return {}; }
                version = true;
                res += crlf ? "#version 460\r\n" : "#version 460\n";
                continue;
            }
            if (!expand_macro(line, "UNIFORM_BUFFER_LAYOUT", true) || !expand_macro(line, "TEXTURE_LAYOUT", false))
                return {};
            if (!expand_set_layout(line)) return {};
            if (vertex && t == "void main()") res += crlf ? "invariant gl_Position;\r\n" : "invariant gl_Position;\n";
            res += line;
        }
        if (branch != Outside || foreignDepth) { fail("unterminated #if block"); return {}; }
        if (!version) { fail("no #version line"); return {}; }
        if (vertex && res.find("invariant gl_Position;") == std::string::npos) { fail("no void main()"); return {}; }
        if (vertex && !out->negatedY) { fail("no SET_POSITION in the #ifdef VULKAN block"); return {}; }
        // the renames dropped above must not be needed by anything that is left
        if (res.find("gl_VertexIndex") != std::string::npos || res.find("gl_InstanceIndex") != std::string::npos) {
            fail("gl_VertexIndex/gl_InstanceIndex left after the conversion");
            return {};
        }
        return res;
    }
};

// ---- pixel shaders, cheaper to run (glsl_rewrite). Cemu writes R600 clauses one by one: every clause tests its
// execution mask again, and every compare is a ?: that uam turns into a predicate, a branch or two moves. On Maxwell a
// predicate costs 13 cycles before it can be used. The same values are written here in forms that compile to one
// arithmetic instruction. Color Splash's most expensive shader: 998 instructions, 67 registers -> 714, 48.

// the original text of a helper function -> its replacement; a function that looks different is left alone
constexpr const char* kFunctions[][2] = {
    {"int clampFI32(int v)\n{\nif( v == 0x7FFFFFFF )\n\treturn floatBitsToInt(1.0);\nelse if( v == 0xFFFFFFFF )\n\t"
     "return floatBitsToInt(0.0);\nreturn floatBitsToInt(clamp(intBitsToFloat(v), 0.0, 1.0));\n}\n",
     // (0xFFFFFFFF is a NaN too, which Maxwell's saturate makes 0)
     "int clampFI32(int v)\n{\n"
     "return mix(floatBitsToInt(clamp(intBitsToFloat(v), 0.0, 1.0)), 0x3f800000, v == 0x7FFFFFFF);\n}\n"},
    {R"(void redcCUBE(vec4 src0, vec4 src1, out vec3 stm, out int faceId)
{
float x = src1.y, y = src1.x, z = src0.x;
float ax = abs(x);
float ay = abs(y);
float az = abs(z);
if (az >= ax && az >= ay)
{
stm = vec3(-y, z < 0.0 ? -x : x, z * 2.0);
faceId = z < 0.0 ? 5 : 4;
}
else if (ay >= ax)
{
stm = vec3(y < 0.0 ? -z : z, x, y * 2.0);
faceId = y < 0.0 ? 3 : 2;
}
else
{
stm = vec3(-y, x < 0.0 ? z : -z, x * 2.0);
faceId = x < 0.0 ? 1 : 0;
}
}
)",
     R"(void redcCUBE(vec4 src0, vec4 src1, out vec3 stm, out int faceId)
{
float x = src1.y, y = src1.x, z = src0.x;
float ax = abs(x), ay = abs(y), az = abs(z);
bool isZ = az >= ax && az >= ay, isY = !isZ && ay >= ax;
float major = mix(mix(x, y, isY), z, isZ);
bool neg = major < 0.0;
float t = mix(mix(mix(-z, z, neg), x, isY), mix(x, -x, neg), isZ);
stm = vec3(mix(-y, mix(z, -z, neg), isY), t, major * 2.0);
faceId = mix(mix(0, 2, isY), 4, isZ) + int(neg);
}
)"},
    {R"(vec3 redcCUBEReverse(vec2 st, int faceId)
{
vec2 tc = (st - vec2(1.5)) * 2.0;
if (faceId == 0) return vec3(1.0, -tc.y, -tc.x);
if (faceId == 1) return vec3(-1.0, -tc.y, tc.x);
if (faceId == 2) return vec3(tc.x, 1.0, tc.y);
if (faceId == 3) return vec3(tc.x, -1.0, -tc.y);
if (faceId == 4) return vec3(tc.x, -tc.y, 1.0);
return vec3(-tc.x, -tc.y, -1.0);
}
)",
     R"(vec3 redcCUBEReverse(vec2 st, int faceId)
{
vec2 tc = (st - vec2(1.5)) * 2.0;
bool neg = (faceId & 1) != 0, isY = (faceId & 6) == 2, isZ = faceId >= 4;
float one = mix(1.0, -1.0, neg);
float a = mix(tc.x, -tc.x, neg), b = mix(tc.y, -tc.y, neg);
return vec3(mix(mix(one, tc.x, isY), a, isZ), mix(-tc.y, one, isY), mix(mix(-a, b, isY), one, isZ));
}
)"}};

// the index after the bracket that closes the one at s[i]; npos: none
size_t after_bracket(const std::string& s, size_t i) {
    int depth = 0;
    for (; i < s.size(); i++) {
        if (s[i] == '(') depth++;
        if (s[i] == ')' && !--depth) return i + 1;
    }
    return std::string::npos;
}
// "X = ((a > b)?(A):(B));" and its float form "X = floatBitsToInt(((a > b)?(A):(B)));" -> mix() or a cast of the bool
void rewrite_select(std::string& line) {
    size_t at = line.find(" = ");
    if (at == std::string::npos) return;
    at += 3;
    const bool bits = line.compare(at, 15, "floatBitsToInt(") == 0;
    size_t open = at + (bits ? 15 : 0);
    const size_t start = open;
    if (bits && line.compare(open, 2, "((") == 0) open++;  // ("((" twice: the select has its own brackets)
    else if (!bits && line.compare(open, 2, "((") == 0) open++;
    if (open >= line.size() || line[open] != '(') return;
    const size_t condEnd = after_bracket(line, open);
    if (condEnd == std::string::npos || condEnd >= line.size() || line[condEnd] != '?') return;
    const std::string cond = line.substr(open, condEnd - open);
    // the end: what closes the brackets opened before the condition
    const std::string tail = std::string(open - start, ')') + (bits ? ")" : "") + ";";
    if (line.size() < tail.size() || line.compare(line.size() - tail.size(), tail.size(), tail) != 0) return;
    const std::string arms = line.substr(condEnd + 1, line.size() - tail.size() - condEnd - 1);
    std::string value;
    if (arms == "(floatBitsToInt(1.0)):(0)" && !bits) value = "floatBitsToInt(float" + cond + ")";
    else if (arms == "1.0:0.0" && bits) value = "floatBitsToInt(float" + cond + ")";
    else if (arms == "-1:0" && !bits) value = "-int" + cond;
    else if (arms.size() && arms[0] == '(') {
        const size_t a = after_bracket(arms, 0);
        if (a == std::string::npos || arms.compare(a, 2, ":(") != 0 || after_bracket(arms, a + 1) != arms.size()) return;
        value = "mix(" + arms.substr(a + 1) + ", " + arms.substr(0, a) + ", " + cond + ")";
        if (bits) value = "floatBitsToInt(" + value + ")";
    } else
        return;
    line = line.substr(0, at) + value + ";";
}

std::string rewrite_pixel(std::string s) {
    std::string out;
    out.reserve(s.size());
    for (size_t p; (p = s.find('\r')) != std::string::npos;) s.erase(p, 1);
    for (auto& f : kFunctions)
        if (const size_t p = s.find(f[0]); p != std::string::npos) s.replace(p, strlen(f[0]), f[1]);
    // two "if( mask ) { }" in a row are one when the first does not change the mask: the clauses' values then stay in
    // one block, which also frees the registers that carried them across the branches
    struct Block { std::string mask; bool changed; };
    std::vector<Block> open;
    std::string closed;  // the mask of a block whose "}" is held back
    for (size_t pos = 0; pos < s.size();) {
        size_t nl = s.find('\n', pos);
        if (nl == std::string::npos) nl = s.size();
        std::string line = s.substr(pos, nl - pos);
        pos = nl + 1;
        const bool maskIf = starts_with(line, "if( activeMaskStackC[") && line.size() > 13 &&
                            line.compare(line.size() - 13, 13, "] == true ) {") == 0;
        const std::string mask = maskIf ? line.substr(4, line.size() - 4 - 12) : "";
        if (!closed.empty()) {
            const bool join = maskIf && mask == closed;
            closed.clear();
            if (join) {
                open.push_back({mask, false});
                continue;
            }
            out += "}\n";
        }
        if (maskIf) {
            open.push_back({mask, false});
        } else if (line == "}") {
            if (!open.empty()) {
                const Block b = open.back();
                open.pop_back();
                if (!b.mask.empty() && !b.changed) {
                    closed = b.mask;
                    continue;
                }
            }
        } else {
            for (char c : line) {
                if (c == '{') open.push_back({"", false});
                if (c == '}' && !open.empty()) open.pop_back();
            }
            if (starts_with(line, "activeMaskStackC["))
                for (Block& b : open)
                    if (!b.mask.empty() && starts_with(line, b.mask.c_str())) b.changed = true;
            rewrite_select(line);
            // GX2's texture size: the level asked for is nearly always 0, and then nobody needs the number of levels
            if (starts_with(line, "int mip = clamp(R") && line.find(", 0, levels - 1);") != std::string::npos) {
                const std::string level = line.substr(16, line.find(',') - 16);
                line = "int mip = " + level + " <= 0 ? 0 : clamp(" + line.substr(16);
            }
        }
        out += line;
        out += '\n';
    }
    if (!closed.empty()) out += "}\n";
    return out;
}

// Cemu keeps the R600 execution mask in variables: a clause ends with a test that sets the mask of the next level, and
// every later clause asks for its level's mask again. Written as real nested branches the masks are gone, and with them
// their predicates and most of the jumps. Reads the top level of main() as a list of blocks; a shader with anything
// else in it (loops, masks used in another way) comes back unchanged.
std::string nest_masks(const std::string& s) {
    std::vector<std::string> in;
    for (size_t pos = 0; pos < s.size();) {
        size_t nl = s.find('\n', pos);
        if (nl == std::string::npos) nl = s.size();
        in.push_back(s.substr(pos, nl - pos));
        pos = nl + 1;
    }
    const auto S = [](int l) { return "activeMaskStack[" + std::to_string(l) + "]"; };
    const auto C = [](int l) { return "activeMaskStackC[" + std::to_string(l) + "]"; };
    size_t i = 0;
    while (i < in.size() && !starts_with(in[i], "activeMaskStackC[1] = true;")) i++;
    if (i == in.size()) return s;
    std::string out;
    for (size_t k = 0; k < i; k++)
        if (!starts_with(in[k], "activeMaskStack") && !starts_with(in[k], "bool activeMaskStack")) out += in[k] + "\n";
    const auto is = [&](size_t k, const std::string& text) { return k < in.size() && in[k] == text; };
    int level = 1;  // open now: the branches of the levels 2 to `level`
    const auto close_to = [&](int l) {
        for (; level > l; level--) out += "}\n";
    };
    for (i++; i < in.size();) {
        const std::string& line = in[i];
        int n = 0;
        if (sscanf(line.c_str(), "if( activeMaskStackC[%d] == true ) {", &n) == 1 && line == "if( " + C(n) + " == true ) {") {
            if (n < 1 || n > level) return s;
            close_to(n);
            size_t end = i + 1;  // its "}"
            for (int depth = 1; end < in.size(); end++) {
                for (char c : in[end]) depth += (c == '{') - (c == '}');
                if (depth <= 0) break;
            }
            if (end >= in.size() || in[end] != "}") return s;
            size_t body = i + 1, last = end;
            // the test at its end, and the other branch, which only clears the masks
            bool test = false;
            if (last - body >= 3 && is(last - 1, C(n + 1) + " = predResult == true && " + C(n) + " == true;") &&
                is(last - 2, S(n) + " = predResult;") && starts_with(in[last - 3], "predResult = ")) {
                if (!is(end + 1, "else {") || !is(end + 2, S(n) + " = false;") || !is(end + 3, C(n + 1) + " = false;") ||
                    !is(end + 4, "}"))
                    return s;
                test = true;
                last -= 2;
            }
            out += "{\n";
            for (size_t k = body; k < last; k++) {
                if (is(k, S(n) + " = " + S(n - 1) + ";") && is(k + 1, C(n + 1) + " = " + C(n) + ";") && test) {
                    k++;  // the next level starts as a copy, and the test at the end replaces it
                    continue;
                }
                out += in[k] + "\n";
            }
            out += "}\n";
            i = end + 1;
            if (test) {
                out += "if (predResult) {\n";
                level = n + 1;
                i = end + 5;
            }
        } else if (sscanf(line.c_str(), "activeMaskStackC[%d] = ", &n) == 1) {
            if (n < 1 || n > level) return s;
            const std::string again = C(n) + " = " + S(n - 1) + " == true && " + C(n - 1) + " == true;";
            if (line != again) return s;
            close_to(n);
            i++;
            if (is(i, S(n - 1) + " = " + S(n - 1) + " == false;")) {  // the other branch of level n
                if (n < 2 || !is(i + 1, again)) return s;
                out += "} else {\n";
                i += 2;
            }
        } else {  // (exports, and the end of main)
            if (starts_with(line, "activeMaskStack")) return s;
            close_to(1);
            out += line + "\n";
            i++;
        }
    }
    return level == 1 && out.find("activeMaskStack") == std::string::npos ? out : s;
}

// A cube map lookup: the R600 turns the direction into a face and a place on it (redcCUBE, then x / |z| + 1.5 for both
// coordinates), and redcCUBEReverse turns them back into a direction for the texture unit, which does the same work once
// more. That is the direction again, divided by its largest part, which a cube lookup ignores. So the lookup takes the
// direction itself: 50 instructions less. Only where every step between the two is followed and is that transform.
std::string cube_directions(const std::string& s) {
    enum : int { kNone, kS, kT, kMajor, kFace, kInverse, kU, kV };  // what a register holds
    std::map<std::string, int> held;
    std::vector<bool> branches;  // the open brackets: does the block run only sometimes?
    const auto strip = [](std::string t) {  // the value without casts and brackets
        for (const char* w : {"floatBitsToInt", "intBitsToFloat", "(", ")", ";"})
            for (size_t p; (p = t.find(w)) != std::string::npos;) t.erase(p, strlen(w));
        return t;
    };
    const auto of = [&](const std::string& name) {
        const auto it = held.find(name);
        return it == held.end() ? int(kNone) : it->second;
    };
    std::string out;
    for (size_t pos = 0; pos < s.size();) {
        size_t nl = s.find('\n', pos);
        if (nl == std::string::npos) nl = s.size();
        std::string line = s.substr(pos, nl - pos);
        pos = nl + 1;
        std::string before;
        const size_t eq = line.find(" = ");
        if (starts_with(line, "redcCUBE(vec4(")) {
            held.clear();
            std::vector<std::string> args;  // z z x y, y x z z
            for (size_t p = 9, e; args.size() < 8 && (e = line.find_first_of(",", p)) != std::string::npos; p = e + 1)
                args.push_back(line.substr(p, e - p));
            for (std::string& a : args) {
                if (starts_with(a, "vec4(")) a.erase(0, 5);
                a = strip(a);
            }
            if (args.size() == 8 && args[0] == args[1] && args[0] == args[6] && args[0] == args[7] && args[2] == args[5] &&
                args[3] == args[4]) {
                const char* cast = line.find("intBitsToFloat(") != std::string::npos ? "intBitsToFloat(" : "(";
                before = std::string("cubeDirection = vec3(") + cast + args[2] + "), " + cast + args[3] + "), " + cast + args[0] + "));\n";
                held = {{"cubeMapSTM.x", kS}, {"cubeMapSTM.y", kT}, {"cubeMapSTM.z", kMajor}, {"floatcubeMapFaceId", kFace}};
            }
        } else if (line == "vec3 cubeMapSTM;") {
            before = "vec3 cubeDirection = vec3(0.0);\n";
        } else if (eq != std::string::npos && line.back() == ';' && line.find_first_of("([{") > eq) {
            const std::string name = line.substr(0, eq), value = strip(line.substr(eq + 3));
            if (const size_t r = line.find("redcCUBEReverse("); r != std::string::npos) {
                const size_t end = after_bracket(line, r + 15);
                const std::string at = end == std::string::npos ? "" : strip(line.substr(r + 15, end - r - 15));  // "R1i.xy,intR1i.z"
                const size_t dot = at.find('.'), face = at.find(",int");
                if (dot != std::string::npos && face == dot + 3) {
                    const std::string reg = at.substr(0, dot + 1);
                    if (of(reg + at[dot + 1]) == kV && of(reg + at[dot + 2]) == kU && of(at.substr(face + 4)) == kFace)
                        line.replace(r, end - r, "cubeDirection");
                }
            }
            int now = of(value);
            if (starts_with(value, "1.0 / abs") && of(value.substr(9)) == kMajor) now = kInverse;
            std::string product = value;  // "a * b + 1.5", also as "mul_nonIEEE(a,b) + 1.5"
            if (starts_with(product, "mul_nonIEEE"))
                if (const size_t comma = product.erase(0, 11).find(','); comma != std::string::npos) product.replace(comma, 1, " * ");
            if (const size_t m = product.find(" * "), p = product.find(" + 1.5"); m != std::string::npos && p == product.size() - 6 && p > m) {
                const int a = of(product.substr(0, m)), b = of(product.substr(m + 3, p - m - 3));
                if (a + b == kS + kInverse && (a == kS || b == kS)) now = kU;
                if (a + b == kT + kInverse && (a == kT || b == kT)) now = kV;
            }
            // a write to several parts, or to a whole register ("R1i.xyzw"), forgets each of them
            const size_t dot = name.find('.');
            const std::string reg = name.substr(0, dot);
            if (dot == std::string::npos)
                std::erase_if(held, [&](const auto& h) { return starts_with(h.first, (reg + ".").c_str()); });
            else
                for (size_t c = dot + 1; c < name.size(); c++) held.erase(reg + "." + name[c]);
            held.erase(name);
            if (now != kNone) held[name] = now;
        } else if (line.find_first_not_of("{}") != std::string::npos && !starts_with(line, "//")) {
            held.clear();  // a branch, a loop, or anything else that is not read here
        }
        for (char c : line) {
            if (c == '{') branches.push_back(line != "{");
            if (c == '}' && !branches.empty()) {
                if (branches.back()) held.clear();
                branches.pop_back();
            }
        }
        out += before + line + "\n";
    }
    return out;
}
}  // namespace

int glsl_rewrite() {
    static const int level = [] {
        const char* e = getenv("WWHD_DK_SHADER_REWRITE");
        return e && *e == '0' ? 0 : e && (*e == '1' || *e == '2') ? *e - '0' : kRewriteRevision;
    }();
    return level;
}

std::string glsl_to_deko(const std::string& cemuGlsl, bool vertex, ConvertedBindings* out) {
    ConvertedBindings scratch;
    if (!out) out = &scratch;
    out->clear();
    Converter c{vertex, out};
    std::string res = c.run(cemuGlsl);
    if (res.empty() && out->error.empty()) out->error = "empty shader";
    if (!vertex && !res.empty() && glsl_rewrite()) res = rewrite_pixel(std::move(res));
    if (!vertex && glsl_rewrite() > 1) res = nest_masks(res);
    if (!vertex && glsl_rewrite() > 2) res = cube_directions(res);
    return res;
}
}  // namespace gfxdk
