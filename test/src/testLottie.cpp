/*
 * Copyright (c) 2024 - 2026 ThorVG project. All rights reserved.

 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:

 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.

 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include "config.h"
#include <thorvg.h>
#ifdef THORVG_LOTTIE_LOADER_SUPPORT
    #include <thorvg_lottie.h>
#endif
#include <fstream>
#include <cstring>
#include <thread>
#include <vector>
#include "testFramework.h"

using namespace tvg;
using namespace std;

#ifdef THORVG_LOTTIE_LOADER_SUPPORT

#ifdef THORVG_CPU_ENGINE_SUPPORT
static vector<uint32_t> renderLottie(const char* json, float frame = 0.0f, const char* resourcePath = nullptr)
{
    vector<uint32_t> buffer(32 * 32);
    auto animation = unique_ptr<Animation>(Animation::gen());
    auto canvas = unique_ptr<SwCanvas>(SwCanvas::gen());
    REQUIRE(canvas->target(buffer.data(), 32, 32, 32, ColorSpace::ARGB8888) == Result::Success);
    REQUIRE(animation->picture()->load(json, strlen(json), "lottie", resourcePath, true) == Result::Success);
    REQUIRE(canvas->add(animation->picture()) == Result::Success);
    if (frame > 0.0f) REQUIRE(animation->frame(frame) == Result::Success);
    REQUIRE(canvas->update() == Result::Success);
    REQUIRE(canvas->draw(true) == Result::Success);
    REQUIRE(canvas->sync() == Result::Success);
    return buffer;
}

TEST_CASE("Lottie legacy byte colors and closing cubic", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto pixels = renderLottie(R"({
        "v":"4.0.0","w":32,"h":32,"ip":0,"op":2,"fr":30,
        "layers":[{"ty":4,"ip":0,"op":2,"ks":{"o":{"k":100}},"shapes":[
            {"ty":"sh","closed":true,"ks":{"k":{"v":[[4,16],[28,16]],"i":[[0,16],[0,0]],"o":[[0,0],[0,16]]}}},
            {"ty":"fl","c":{"k":[25,80,160,255]},"o":{"k":100}}
        ]}]})");
    REQUIRE(pixels[20 * 32 + 16] == 0xff1950a0);
    REQUIRE(pixels[10 * 32 + 16] == 0);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie shape color encoding follows the exporter version", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto sample = [](const char* rgba, const char* version) {
        string json = R"({"w":32,"h":32,"ip":0,"op":2,"fr":30,
            "layers":[{"ty":4,"ip":0,"op":2,"ks":{"o":{"k":100}},"shapes":[
                {"ty":"rc","p":{"k":[16,16]},"s":{"k":[32,32]},"r":{"k":0}},
                {"ty":"fl","c":{"k":)";
        json += rgba;
        json += R"(},"o":{"k":100}}]}],"v":")";
        json += version;
        json += R"("})";
        return renderLottie(json.c_str())[16 * 32 + 16];
    };
    REQUIRE(sample("[25,80,160,128]", "4.0.0") == 0xff1950a0);
    REQUIRE(sample("[1,0,0,1]", "4.1.8") == 0xff010000);
    REQUIRE(sample("[1,0,0,1]", "4.1.9") == 0xffff0000);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie legacy path closure is independent of key order", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto pixels = renderLottie(R"({
        "w":32,"h":32,"ip":0,"op":2,"fr":30,
        "layers":[{"ty":4,"ip":0,"op":2,"ks":{"o":{"k":100}},"shapes":[
            {"ty":"sh","ks":{"k":{"v":[[4,16],[28,16]],"i":[[0,16],[0,0]],"o":[[0,0],[0,16]]}},"closed":true},
            {"ty":"sh","ks":{"k":{"c":false,"v":[[4,16],[28,16]],"i":[[0,-16],[0,0]],"o":[[0,0],[0,-16]]}},"closed":true},
            {"ty":"fl","c":{"k":[1,0,0,1]},"o":{"k":100}}
        ]}]})");
    REQUIRE(pixels[20 * 32 + 16] == 0xffff0000);
    REQUIRE(pixels[10 * 32 + 16] == 0);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie legacy mask closure applies to animated paths", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto pixels = renderLottie(R"({
        "v":"4.0.0","w":32,"h":32,"ip":0,"op":3,"fr":30,
        "layers":[{"ty":1,"ip":0,"op":3,"ks":{"o":{"k":100}},"sw":32,"sh":32,"sc":"#ffffff",
        "masksProperties":[{"mode":"a","pt":{"k":[
            {"t":0,"s":[{"v":[[4,16],[28,16]],"i":[[0,16],[0,0]],"o":[[0,0],[0,16]]}],
             "e":[{"v":[[4,16],[28,16]],"i":[[0,-16],[0,0]],"o":[[0,0],[0,-16]]}]},
            {"t":1}
        ]},"cl":true,"o":{"k":100}}]}]})",
                               1.0f);
    REQUIRE(pixels[10 * 32 + 16] == 0xffffffff);
    REQUIRE(pixels[20 * 32 + 16] == 0);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie masks intersect the accumulated coverage", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto pixels = renderLottie(R"({
        "w":32,"h":32,"ip":0,"op":2,"fr":30,
        "layers":[{"ty":1,"ip":0,"op":2,"ks":{"o":{"k":100}},"sw":32,"sh":32,"sc":"#ffffff",
        "masksProperties":[
            {"mode":"a","pt":{"k":{"c":true,"v":[[0,0],[16,0],[16,32],[0,32]],"i":[[0,0],[0,0],[0,0],[0,0]],"o":[[0,0],[0,0],[0,0],[0,0]]}}},
            {"mode":"a","pt":{"k":{"c":true,"v":[[16,0],[32,0],[32,32],[16,32]],"i":[[0,0],[0,0],[0,0],[0,0]],"o":[[0,0],[0,0],[0,0],[0,0]]}}},
            {"mode":"i","pt":{"k":{"c":true,"v":[[0,0],[32,0],[32,16],[0,16]],"i":[[0,0],[0,0],[0,0],[0,0]],"o":[[0,0],[0,0],[0,0],[0,0]]}}}
        ]}]})");
    REQUIRE(pixels[8 * 32 + 8] == 0xffffffff);
    REQUIRE(pixels[8 * 32 + 24] == 0xffffffff);
    REQUIRE(pixels[24 * 32 + 8] == 0);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie inverted masks combine independently of key order", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    for (auto mode : {"\"inv\":true,\"mode\":\"i\"", "\"mode\":\"i\",\"inv\":true", "\"mode\":\"a\",\"inv\":true"}) {
        string json = R"({
            "w":32,"h":32,"ip":0,"op":2,"fr":30,
            "layers":[{"ty":1,"ip":0,"op":2,"ks":{"o":{"k":100}},"sw":32,"sh":32,"sc":"#ffffff",
            "masksProperties":[
                {"mode":"a","pt":{"k":{"c":true,"v":[[0,0],[16,0],[16,32],[0,32]],"i":[[0,0],[0,0],[0,0],[0,0]],"o":[[0,0],[0,0],[0,0],[0,0]]}}},
                {)";
        json += mode;
        json += R"(,"pt":{"k":{"c":true,"v":[[0,0],[32,0],[32,16],[0,16]],"i":[[0,0],[0,0],[0,0],[0,0]],"o":[[0,0],[0,0],[0,0],[0,0]]}}}
            ]}]})";
        auto pixels = renderLottie(json.c_str());
        auto add = strstr(mode, "\"a\"") != nullptr;
        REQUIRE(pixels[8 * 32 + 8] == (add ? 0xffffffff : 0));
        REQUIRE(pixels[8 * 32 + 24] == 0);
        REQUIRE(pixels[24 * 32 + 8] == 0xffffffff);
        REQUIRE(pixels[24 * 32 + 24] == (add ? 0xffffffff : 0));
    }
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie intersects after a subtractive first mask", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto pixels = renderLottie(R"({
        "w":32,"h":32,"ip":0,"op":2,"fr":30,
        "layers":[{"ty":1,"ip":0,"op":2,"ks":{"o":{"k":100}},"sw":32,"sh":32,"sc":"#ffffff",
        "masksProperties":[
            {"mode":"s","pt":{"k":{"c":true,"v":[[0,0],[16,0],[16,32],[0,32]],"i":[[0,0],[0,0],[0,0],[0,0]],"o":[[0,0],[0,0],[0,0],[0,0]]}}},
            {"mode":"i","pt":{"k":{"c":true,"v":[[0,0],[32,0],[32,16],[0,16]],"i":[[0,0],[0,0],[0,0],[0,0]],"o":[[0,0],[0,0],[0,0],[0,0]]}}}
        ]}]})");
    REQUIRE(pixels[8 * 32 + 8] == 0);
    REQUIRE(pixels[8 * 32 + 24] == 0xffffffff);
    REQUIRE(pixels[24 * 32 + 8] == 0);
    REQUIRE(pixels[24 * 32 + 24] == 0);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie time remapping preserves decimal frame boundaries", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto sample = [](const char* time) {
        string json = R"({"w":32,"h":32,"ip":0,"op":100,"fr":100,
            "layers":[{"ty":0,"ip":0,"op":100,"refId":"pre","w":32,"h":32,"ks":{"o":{"k":100}},"tm":{"k":)";
        json += time;
        json += R"(}}],"assets":[{"id":"pre","layers":[
            {"ty":1,"ip":58,"op":100,"ks":{"o":{"k":100}},"sw":32,"sh":32,"sc":"#ffffff"}]}]})";
        return renderLottie(json.c_str())[16 * 32 + 16];
    };
    REQUIRE(sample("0.57999999") == 0);
    REQUIRE(sample("0.58") == 0xffffffff);
    REQUIRE(sample("0.58000001") == 0xffffffff);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie fractional layer boundaries preserve the last visible frame", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto pixels = renderLottie(R"({
        "w":32,"h":32,"ip":0,"op":3,"fr":30,
        "layers":[
            {"ty":1,"ip":1.00000001,"op":3,"ks":{"o":{"k":100}},"sw":32,"sh":32,"sc":"#ff0000"},
            {"ty":1,"ip":0,"op":1.00000001,"ks":{"o":{"k":100}},"sw":32,"sh":32,"sc":"#00ff00"}
        ]})",
                               1.0f);
    REQUIRE(pixels[16 * 32 + 16] == 0xff00ff00);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie line selector measures only the current wrapped line", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto pixels = renderLottie(R"json({
        "w":32,"h":32,"ip":0,"op":2,"fr":30,
        "fonts":{"list":[{"fName":"Box","fFamily":"Box","fStyle":"Regular","ascent":100}]},
        "chars":[{"ch":"X","style":"Regular","w":100,"fFamily":"Box","data":{"shapes":[
            {"ty":"gr","it":[{"ty":"sh","ks":{"k":{"c":true,"v":[[0,0],[100,0],[100,-100],[0,-100]],
            "i":[[0,0],[0,0],[0,0],[0,0]],"o":[[0,0],[0,0],[0,0],[0,0]]}}}]}
        ]}}],
        "layers":[{"ty":5,"ip":0,"op":2,"ks":{"o":{"k":100},"p":{"k":[4,0]}},"t":{
            "d":{"k":[{"s":{"s":20,"f":"Box","t":"XX","sz":[21,64],"j":0,"lh":20,"fc":[1,0,0]},"t":0}]},
            "m":{"g":3,"a":{"k":[0,0]}},
            "a":[{"s":{"t":0,"a":{"k":100},"b":1,"sh":1,"s":{"k":0},"e":{"k":100},"r":1},"a":{"s":{"k":[50,50,100]}}}]
        }}]
    })json");
    REQUIRE(pixels[15 * 32 + 10] == 0xffff0000);
    REQUIRE(pixels[15 * 32 + 20] == 0);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie text selector scales a glyph about its center", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto pixels = renderLottie(R"json({
        "w":32,"h":32,"ip":0,"op":2,"fr":30,
        "fonts":{"list":[{"fName":"Box","fFamily":"Box","fStyle":"Regular","ascent":100}]},
        "chars":[{"ch":"X","style":"Regular","w":100,"fFamily":"Box","data":{"shapes":[
            {"ty":"gr","it":[{"ty":"sh","ks":{"k":{"c":true,"v":[[0,0],[100,0],[100,-100],[0,-100]],
            "i":[[0,0],[0,0],[0,0],[0,0]],"o":[[0,0],[0,0],[0,0],[0,0]]}}}]}
        ]}}],
        "layers":[{"ty":5,"ip":0,"op":2,"ks":{"o":{"k":100},"p":{"k":[4,24]}},"t":{
            "d":{"k":[{"s":{"s":20,"f":"Box","t":"X","j":0,"lh":20,"fc":[1,0,0]},"t":0}]},
            "m":{"g":1,"a":{"k":[0,0]}},
            "a":[{"s":{"t":0,"a":{"k":100},"b":1,"sh":1,"s":{"k":0},"e":{"k":100},"r":1},"a":{"s":{"k":[50,50,100]}}}]
        }}]
    })json");
    // A 20px glyph at x=4 shrinks to [9, 19) when scaled about x=14.
    REQUIRE(pixels[18 * 32 + 6] == 0);
    REQUIRE(pixels[18 * 32 + 16] == 0xffff0000);
    REQUIRE(pixels[18 * 32 + 21] == 0);
    REQUIRE(Initializer::term() == Result::Success);
}

#ifdef THORVG_LOTTIE_EXPRESSIONS_SUPPORT
TEST_CASE("Lottie trace distance along a cubic", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto pixels = renderLottie(R"json({
        "w":32,"h":32,"ip":0,"op":2,"fr":30,
        "layers":[
            {"ty":1,"ind":1,"ip":0,"op":2,"sw":4,"sh":4,"sc":"#ff0000","ks":{"o":{"k":100},
             "p":{"k":[0,0],"x":"var path=thisComp.layer('bar')('ADBE Root Vectors Group')(1)('ADBE Vector Shape');var $bm_rt=path.pointOnPath(0.5);"}}},
            {"ty":4,"ind":2,"nm":"bar","ip":0,"op":2,"ks":{"o":{"k":100}},"shapes":[
                {"ty":"sh","ks":{"k":{"c":false,"v":[[0,16],[24,16]],"i":[[0,0],[-24,0]],"o":[[0,0],[0,0]]}}}
            ]}
        ]
    })json");
    // The midpoint is x = 12 by distance, but x = 3 at t = 0.5.
    REQUIRE(pixels[18 * 32 + 14] == 0xffff0000);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie trace transform before the source is drawn", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto pixels = renderLottie(R"json({
        "w":32,"h":32,"ip":0,"op":2,"fr":30,
        "layers":[
            {"ty":4,"ind":1,"nm":"source","ip":0,"op":2,"ks":{"p":{"k":[12,8]},"o":{"k":100}},"shapes":[]},
            {"ty":1,"ind":2,"ip":0,"op":2,"sw":4,"sh":4,"sc":"#ff0000","ks":{"o":{"k":100},
             "p":{"k":[0,0],"x":"var $bm_rt=thisComp.layer('source').toComp([4,8]);"}}}
        ]
    })json");
    REQUIRE(pixels[18 * 32 + 18] == 0xffff0000);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie trace tangent at the midpoint of a short cubic", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    const char* json = R"json({
        "w":32,"h":32,"ip":0,"op":2,"fr":1,
        "layers":[
            {"ty":1,"ind":1,"ip":0,"op":2,"sw":4,"sh":4,"sc":"#ff0000","ks":{"o":{"k":100},
             "p":{"k":[0,0],"x":"var path=thisComp.layer('bar')('ADBE Root Vectors Group')(1)('ADBE Vector Shape');var t=path.tangentOnPath(0.5);var $bm_rt=[16+10*t[0],16+10*t[1]];"}}},
            {"ty":4,"ind":2,"nm":"bar","ip":0,"op":2,"ks":{"o":{"k":100}},"shapes":[
                {"ty":"sh","ks":{"k":{"v":[[0,0],[4,0]],"i":[[0,0],[-1,1]],"o":[[1,1],[0,0]],"c":false}}}]}]})json";
    REQUIRE(renderLottie(json, 1.0f)[18 * 32 + 28] == 0xffff0000);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie forward tangent starts on the outgoing segment", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    const char* json = R"json({
        "w":32,"h":32,"ip":0,"op":2,"fr":1,"layers":[
            {"ty":1,"ip":0,"op":2,"sw":4,"sh":4,"sc":"#ff0000","ks":{"o":{"k":100},
             "p":{"k":[0,0],"x":"var path=thisComp.layer('bar')('ADBE Root Vectors Group')(1)('ADBE Vector Shape');var t=path.tangentOnPath(0.5+time*0.01);var $bm_rt=[16+10*t[0],16+10*t[1]];"}}},
            {"ty":4,"nm":"bar","ip":0,"op":2,"ks":{"o":{"k":100}},"shapes":[
                {"ty":"sh","ks":{"k":{"v":[[0,0],[10,0],[10,10]],"i":[[0,0],[-3,0],[0,-3]],"o":[[3,0],[0,3],[0,0]],"c":false}}}]}]})json";
    REQUIRE(renderLottie(json)[18 * 32 + 18] == 0xffff0000);
    REQUIRE(renderLottie(json, 1.0f)[28 * 32 + 18] == 0xffff0000);
    REQUIRE(Initializer::term() == Result::Success);
}

static vector<uint32_t> traceEndpoint(bool closed)
{
    string json = R"json({
        "w":32,"h":32,"ip":0,"op":2,"fr":30,
        "layers":[
            {"ty":1,"ind":1,"ip":0,"op":2,"sw":4,"sh":4,"sc":"#ff0000","ks":{"o":{"k":100},
             "p":{"k":[0,0],"x":"var path=thisComp.layer('bar')('ADBE Root Vectors Group')(1)('ADBE Vector Shape');var t=path.tangentOnPath(1);var $bm_rt=[16+10*t[0],16+10*t[1]];"}}},
            {"ty":4,"ind":2,"nm":"bar","ip":0,"op":2,"ks":{"o":{"k":100}},"shapes":[
                {"ty":"sh","ks":{"k":{"c":)json";
    json += closed ? "true" : "false";
    json += R"json(,"v":[[4,4],[20,4],[20,20]],"i":[[0,0],[0,0],[0,0]],"o":[[0,0],[0,0],[0,0]]}}}
            ]}
        ]
    })json";
    return renderLottie(json.c_str());
}

TEST_CASE("Lottie trace tangent at path endpoints", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    REQUIRE(traceEndpoint(true)[18 * 32 + 18] == 0xffff0000);
    REQUIRE(traceEndpoint(false)[18 * 32 + 18] == 0xffff0000);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie trace progress loops after the last key", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto json = R"json({
        "w":32,"h":32,"ip":0,"op":10,"fr":30,
        "layers":[{"ty":1,"ind":1,"ip":0,"op":10,"sw":4,"sh":4,"sc":"#ff0000",
            "ks":{"o":{"k":100},"p":{"k":[0,0],"x":"var $bm_rt=[thisLayer.effect('Trace')('Progress').value,8];"}},
            "ef":[{"ty":5,"nm":"Trace","ef":[
                {"ty":0,"nm":"Progress","v":{"k":[{"t":0,"s":[20],"h":1},{"t":4,"s":[4]}],
                 "x":"var $bm_rt=thisProperty.propertyGroup(1)('Loop') == true ? thisProperty.loopOut('cycle') : value;"}},
                {"ty":7,"nm":"Loop","v":{"k":1}}
            ]}]
        }]
    })json";
    REQUIRE(renderLottie(json, 4)[10 * 32 + 6] == 0xffff0000);
    REQUIRE(renderLottie(json, 5)[10 * 32 + 22] == 0xffff0000);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie slider dependencies follow names in either order", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    string progress = R"json({"ty":0,"nm":"Progress","v":{"k":12,"x":"var $bm_rt=thisLayer.effect('Trace')('Other').value;"}})json";
    string other = R"json({"ty":0,"nm":"Other","v":{"k":12,"x":"var $bm_rt=10+time*30;"}})json";
    for (auto& props : {progress + "," + other, other + "," + progress}) {
        string json = R"json({
            "w":32,"h":32,"ip":0,"op":10,"fr":30,
            "layers":[{"ty":1,"ind":1,"ip":0,"op":10,"sw":4,"sh":4,"sc":"#ff0000",
            "ks":{"o":{"k":100},"p":{"k":[0,0],"x":"var p=thisLayer.effect('Trace')('Progress');var $bm_rt=[p.value,p];"}},
            "ef":[{"ty":5,"nm":"Trace","ef":[)json"
            + props + "]}]}]}";
        REQUIRE(renderLottie(json.c_str(), 1)[12 * 32 + 12] == 0xffff0000);
        REQUIRE(renderLottie(json.c_str(), 8)[19 * 32 + 19] == 0xffff0000);
    }
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie re-evaluates an undefined slider on the next frame", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    const char* json = R"json({
        "w":32,"h":32,"ip":0,"op":3,"fr":1,"layers":[{
            "ty":1,"ip":0,"op":3,"sw":4,"sh":4,"sc":"#ff0000",
            "ks":{"o":{"k":100},"p":{"k":[0,0],"x":"var $bm_rt=[thisLayer.effect('Trace')('A').value,8];"}},
            "ef":[{"ty":5,"nm":"Trace","ef":[{"ty":0,"nm":"A","v":{"k":3,"x":"var $bm_rt=time>0 ? 15 : undefined;"}}]}]
        }]})json";
    REQUIRE(renderLottie(json)[10 * 32 + 5] == 0xffff0000);
    REQUIRE(renderLottie(json, 1.0f)[10 * 32 + 17] == 0xffff0000);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie cyclic slider reads its base value", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto pixels = renderLottie(R"json({
        "w":32,"h":32,"ip":0,"op":2,"fr":30,
        "layers":[{"ty":1,"ind":1,"ip":0,"op":2,"sw":4,"sh":4,"sc":"#ff0000",
            "ks":{"o":{"k":100},"p":{"k":[0,0],"x":"var $bm_rt=[thisLayer.effect('Trace')('A').value,8];"}},
            "ef":[{"ty":5,"nm":"Trace","ef":[
                {"ty":0,"nm":"A","v":{"k":12,"x":"var $bm_rt=thisLayer.effect('Trace')('A').value+4;"}}
            ]}]
        }]
    })json");
    REQUIRE(pixels[10 * 32 + 18] == 0xffff0000);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie layer control resolves an expression-driven target", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto pixels = renderLottie(R"json({
        "w":32,"h":32,"ip":0,"op":2,"fr":30,
        "layers":[
            {"ty":4,"ind":7,"ip":0,"op":2,"ks":{"p":{"k":[0,0],"x":"var $bm_rt=[12,8];"},"o":{"k":100}},"shapes":[]},
            {"ty":1,"ind":2,"ip":0,"op":2,"sw":4,"sh":4,"sc":"#ff0000",
             "ef":[{"ty":5,"nm":"Trace","ef":[{"ty":10,"nm":"Target","v":{"k":7}}]}],
             "ks":{"o":{"k":100},"p":{"k":[0,0],"x":"var $bm_rt=thisLayer.effect('Trace')('Target').toComp([4,8]);"}}}
        ]
    })json");
    REQUIRE(pixels[18 * 32 + 18] == 0xffff0000);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie samples distances on the evaluated path", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto pixels = renderLottie(R"json({
        "w":32,"h":32,"ip":0,"op":2,"fr":1,"layers":[
            {"ty":1,"ip":0,"op":2,"sw":4,"sh":4,"sc":"#ff0000","ks":{"o":{"k":100},
             "p":{"k":[0,0],"x":"var p=thisComp.layer('bar')('ADBE Root Vectors Group')(1)('ADBE Vector Shape');var $bm_rt=p.pointOnPath(0.5);"}}},
            {"ty":4,"nm":"bar","ip":0,"op":2,"ks":{"o":{"k":100}},"shapes":[
                {"ty":"sh","ks":{"k":{"v":[[0,8],[3,8],[24,8]],"i":[[0,0],[0,0],[0,0]],"o":[[0,0],[0,0],[0,0]],"c":false},
                 "x":"var $bm_rt=createPath([[0,8],[12,8],[24,8]],[],[],false);"}}]}]})json");
    REQUIRE(pixels[10 * 32 + 14] == 0xffff0000);
    REQUIRE(pixels[10 * 32 + 19] == 0);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie expression rebuilds a path from its vertices", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto pixels = renderLottie(R"json({
        "w":32,"h":32,"ip":0,"op":2,"fr":30,
        "layers":[{"ty":4,"ip":0,"op":2,"ks":{"o":{"k":100}},"shapes":[
            {"ty":"sh","ks":{"k":{"c":true,"v":[[0,0],[8,0],[8,8],[0,8]],"i":[[0,0],[0,0],[0,0],[0,0]],"o":[[0,0],[0,0],[0,0],[0,0]]},
             "x":"var p=thisProperty.points(); for(var i=0;i<p.length;++i)p[i][0]+=16; var $bm_rt=createPath(p,thisProperty.inTangents(),thisProperty.outTangents(),thisProperty.isClosed());"}},
            {"ty":"fl","c":{"k":[1,0,0,1]},"o":{"k":100}}
        ]}]})json");
    REQUIRE(pixels[4 * 32 + 4] == 0);
    REQUIRE(pixels[4 * 32 + 20] == 0xffff0000);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie expression samples a path before a dynamic trim", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto pixels = renderLottie(R"json({
        "w":32,"h":32,"ip":0,"op":2,"fr":30,
        "layers":[
            {"ty":1,"ind":1,"ip":0,"op":2,"sw":4,"sh":4,"sc":"#ff0000","ks":{"o":{"k":100},
             "p":{"k":[0,0],"x":"var path=thisComp.layer('bar')('ADBE Root Vectors Group')(1)('ADBE Vector Shape');var $bm_rt=path.pointOnPath(0.5);"}}},
            {"ty":4,"ind":2,"nm":"bar","ip":0,"op":2,"ks":{"o":{"k":100}},"shapes":[
                {"ty":"sh","ks":{"k":{"c":false,"v":[[0,16],[32,16]],"i":[[0,0],[0,0]],"o":[[0,0],[0,0]]}}},
                {"ty":"tm","s":{"k":0,"x":"var $bm_rt=50;"},"e":{"k":100},"o":{"k":0},"m":1},
                {"ty":"st","c":{"k":[1,0,0,1]},"w":{"k":4},"o":{"k":0}}
            ]}
        ]
    })json");
    REQUIRE(pixels[18 * 32 + 18] == 0xffff0000);
    REQUIRE(pixels[2 * 32 + 2] == 0);
    REQUIRE(Initializer::term() == Result::Success);
}

#ifdef THORVG_FILE_IO_SUPPORT
TEST_CASE("Lottie footage rejects parent paths across asset fields", "[tvgLottie]")
{
    REQUIRE(Initializer::init(0) == Result::Success);
    auto pixels = renderLottie(R"json({
        "w":32,"h":32,"ip":0,"op":2,"fr":30,
        "assets":[{"id":"v","u":".","p":"./res/footage-values.json","t":3}],
        "layers":[
            {"ty":15,"ind":1,"nm":"V","refId":"v","ip":0,"op":2,"ks":{"o":{"k":100}}},
            {"ty":1,"ind":2,"ip":0,"op":2,"sw":32,"sh":32,"sc":"#ff0000",
             "ks":{"o":{"k":0,"x":"var $bm_rt=thisComp.layer('V') === undefined ? 100 : 0;"}}}
        ]
    })json",
                               0.0f, TEST_DIR);
    REQUIRE(pixels[16 * 32 + 16] == 0xffff0000);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie footage validates the array name in an indexed label", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto pixels = renderLottie(R"json({
        "w":32,"h":32,"ip":0,"op":2,"fr":30,
        "assets":[{"id":"values","u":"","p":"footage-values.json","e":0,"t":3}],
        "layers":[
            {"ty":15,"ind":1,"nm":"Values","refId":"values","ip":0,"op":2,"ks":{"o":{"k":100}}},
            {"ty":1,"ind":2,"ip":0,"op":2,"sw":32,"sh":32,"sc":"#ff0000",
             "ks":{"o":{"k":0,"x":"var a=thisComp.layer('Values')('Data')('Outline')('samples'); var $bm_rt=a('anything 0') || a('-0') || a('1') ? 0 : a(0)('opacity');"}}}
        ]
    })json",
                               0.0f, TEST_DIR);
    REQUIRE(pixels[16 * 32 + 16] == 0xffff0000);
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie footage exposes local JSON array values to expressions", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    auto pixels = renderLottie(R"json({
        "w":32,"h":32,"ip":0,"op":2,"fr":30,
        "assets":[{"id":"values","u":"","p":"footage-values.json","e":0,"t":3}],
        "layers":[
            {"ty":15,"ind":1,"nm":"Values","refId":"values","ip":0,"op":2,"ks":{"o":{"k":100}}},
            {"ty":1,"ind":2,"ip":0,"op":2,"sw":32,"sh":32,"sc":"#ff0000",
             "ks":{"o":{"k":0,"x":"var sample=thisComp.layer('Values')('Data')('Outline')('samples')('samples 0'); var $bm_rt=sample('visible') && sample('label') === '赤' ? sample('opacity') : 0;"}}}
        ]
    })json",
                               0.0f, TEST_DIR);
    REQUIRE(pixels[16 * 32 + 16] == 0xffff0000);
    REQUIRE(Initializer::term() == Result::Success);
}
#endif
#endif
#endif

TEST_CASE("Lottie Coverages", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    {
        #define TEST_CNT 12

        const char* names[TEST_CNT] = {
            "test3.lot",
            "test4.lot",
            "test5.lot",
            "test6.lot",
            "test7.lot",
            "test8.lot",
            "test9.lot",
            "test10.lot",
            "test11.lot",
            "test12.lot",
            "test13.lot",
            "test14.lot"
        };

        auto animation = unique_ptr<LottieAnimation>(LottieAnimation::gen());
        REQUIRE(animation);

        auto picture = animation->picture();

        for (int i = 0; i < TEST_CNT; ++i) {
            char buf[100];
            snprintf(buf, sizeof(buf), TEST_DIR"/%s", names[i]);
            REQUIRE(picture->load(buf) == Result::Success);
            REQUIRE(animation->frame(0.0f) == Result::InsufficientCondition);
            REQUIRE(animation->frame(animation->totalFrame() * 0.5f) == Result::Success);
            REQUIRE(animation->frame(animation->totalFrame()) == Result::Success);
        }
    }
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie Negative", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    {
        auto animation = unique_ptr<LottieAnimation>(LottieAnimation::gen());
        REQUIRE(animation);

        auto picture = animation->picture();

        REQUIRE(picture->load(TEST_DIR"/test1.svg") == Result::Success);
        REQUIRE(animation->frame(0.0f) == Result::NonSupport);
        REQUIRE(animation->frame(animation->totalFrame() * 0.5f) == Result::NonSupport);
        REQUIRE(animation->frame(animation->totalFrame()) == Result::NonSupport);
        REQUIRE(animation->tweenTo(50.0f) == Result::InsufficientCondition);
    }
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie Slot", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    {
        auto animation = unique_ptr<LottieAnimation>(LottieAnimation::gen());
        REQUIRE(animation);

        auto picture = animation->picture();

        //Negative: slot generation before loaded
        REQUIRE(animation->gen(R"({"stroke_width":{"p":{"a":0,"k":10}}})") == 0);

        //Animation load with default slot
        REQUIRE(picture->load(TEST_DIR"/slot.lot") == Result::Success);

        //Negative: invalid slots
        REQUIRE(animation->gen("") == 0);
        REQUIRE(animation->gen("{}") == 0);
        REQUIRE(animation->gen(R"({"no_such_sid":{"p":{"a":0,"k":10}}})") == 0);
        REQUIRE(animation->apply(1) == Result::InvalidArguments);
        REQUIRE(animation->del(0) == Result::InvalidArguments);

        //Slot Test 1: Property Types
        const char* slots = R"({
            "stroke_width":{"p":{"a":0,"k":10}},
            "gradient_stroke_width":{"p":{"a":0,"k":30}},
            "trim_start":{"p":{"a":0,"k":25}},
            "time_remap":{"p":{"a":0,"k":1.5}},
            "rectangle_size":{"p":{"a":0,"k":[200,120]}},
            "rectangle_position":{"p":{"a":0,"k":[400,400]}},
            "rect_opacity":{"p":{"a":0,"k":50}},
            "lottie-icon-outline":{"p":{"a":0,"k":[0,0,1]}},
            "gradient_fill":{"p":{"p":2,"k":{"a":0,"k":[0,0.1,0.1,0.2,1,1,0.1,0.2,0.1,1]}}},
            "bezier_path":{"p":{"a":0,"k":{"c":true,"i":[[0,0],[0,0],[0,0]],"o":[[0,0],[0,0],[0,0]],"v":[[-50,-50],[50,-50],[0,50]]}}},
            "text_doc":{"p":{"k":[{"s":{"f":"Ubuntu Light Italic","t":"ThorVG!","j":0,"s":48,"fc":[1,1,1]},"t":0}]}},
            "path_img":{"p":{"id":"image_0","w":200,"h":300,"u":"images/","p":"logo.png","e":0}}
        })";

        auto id = animation->gen(slots);
        REQUIRE(id > 0);
        REQUIRE(animation->apply(id) == Result::Success);
        REQUIRE(animation->apply(id) == Result::Success); //redundant
        REQUIRE(animation->apply(0) == Result::Success);
        REQUIRE(animation->apply(id) == Result::Success); //reapply
        REQUIRE(animation->del(id) == Result::Success);

        //Slot Test 2: Keyframes
        const char* animated = R"({
            "transform_id":{"p":{"a":1,"k":[{"i":{"x":0.833,"y":0.833},"o":{"x":0.167,"y":0.167},"s":[100,100],"t":0},{"s":[200,300],"t":100}]}},
            "rectangle_radius":{"p":{"a":1,"k":[{"i":{"x":0.833,"y":0.833},"o":{"x":0.167,"y":0.167},"s":[0],"t":0},{"s":[60],"t":100}]}},
            "bezier_path":{"p":{"a":1,"k":[{"i":{"x":0.833,"y":0.833},"o":{"x":0.167,"y":0.167},"t":0,"s":[{"c":true,"i":[[0,0],[0,0],[0,0]],"o":[[0,0],[0,0],[0,0]],"v":[[-50,-50],[50,-50],[0,50]]}]},{"t":100,"s":[{"c":true,"i":[[0,0],[0,0],[0,0]],"o":[[0,0],[0,0],[0,0]],"v":[[-80,-80],[80,-80],[0,80]]}]}]}}
        })";

        uint32_t buffer[1] = {};
        auto canvas = unique_ptr<SwCanvas>(SwCanvas::gen());
        REQUIRE(canvas->target(buffer, 1, 1, 1, ColorSpace::ARGB8888) == Result::Success);
        REQUIRE(canvas->add(picture) == Result::Success);
        auto checkPosition = [&](float offset) {
            REQUIRE(canvas->update() == Result::Success);
            auto anchor = picture->paint(Accessor::id("Anchor"));
            REQUIRE(anchor);
            REQUIRE(const_cast<Paint*>(anchor)->transform().e13 == offset);
        };

        // Applying and clearing the slot must move Anchor without advancing the frame.
        checkPosition(0.0f);
        auto animatedId = animation->gen(animated);
        REQUIRE(animatedId > 0);
        REQUIRE(animation->apply(animatedId) == Result::Success);
        checkPosition(-156.0f);
        REQUIRE(animation->apply(0) == Result::Success);
        checkPosition(0.0f);
        REQUIRE(animation->del(animatedId) == Result::Success);

        //Slot Test 3: Expression
        const char* expressions = R"({"rect_rotation":{"p":{"x":"var $bm_rt = time * 360;"}},"rect_scale":{"p":{"x":"var $bm_rt = [];$bm_rt[0] = value[0] + Math.cos(2 * Math.PI * time) * 100;$bm_rt[1] = value[1];"}},"rect_position":{"p":{"x":"var $bm_rt = [];$bm_rt[0] = value[0] + Math.cos(2 * Math.PI * time) * 100;$bm_rt[1] = value[1];"}}})";

        auto expressionId = animation->gen(expressions);
        REQUIRE(expressionId > 0);
        REQUIRE(animation->apply(expressionId) == Result::Success);
        REQUIRE(animation->apply(0) == Result::Success);
        REQUIRE(animation->del(expressionId) == Result::Success);
    }
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie Marker", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    {
        auto animation = unique_ptr<LottieAnimation>(LottieAnimation::gen());
        REQUIRE(animation);

        auto picture = animation->picture();

        //Set marker name before loaded
        REQUIRE(animation->segment("sectionC") == Result::InsufficientCondition);

        // Get marker info before loaded
        float markerBegin, markerEnd;
        REQUIRE(animation->marker(0, &markerBegin, &markerEnd) == nullptr);

        //Animation load
        REQUIRE(picture->load(TEST_DIR"/segment.lot") == Result::Success);

        //Set marker
        REQUIRE(animation->segment("sectionA") == Result::Success);

        //Set marker by invalid name
        REQUIRE(animation->segment("") == Result::InvalidArguments);

        //Get marker count
        REQUIRE(animation->markersCnt() == 3);

        // Get marker name and segment by index
        REQUIRE(!strcmp(animation->marker(0, &markerBegin, &markerEnd), "sectionA"));
        REQUIRE(markerBegin == 0.0f);
        REQUIRE(markerEnd == 22.0f);

        REQUIRE(!strcmp(animation->marker(1, &markerBegin, &markerEnd), "sectionB"));
        REQUIRE(markerBegin == 22.0f);
        REQUIRE(markerEnd == 33.0f);

        REQUIRE(!strcmp(animation->marker(2, &markerBegin, &markerEnd), "sectionC"));
        REQUIRE(markerBegin == 33.0f);
        REQUIRE(markerEnd == 63.0f);

        // Get marker with only begin
        REQUIRE(!strcmp(animation->marker(0, &markerBegin, nullptr), "sectionA"));
        REQUIRE(markerBegin == 0.0f);

        // Get marker with only end
        REQUIRE(!strcmp(animation->marker(0, nullptr, &markerEnd), "sectionA"));
        REQUIRE(markerEnd == 22.0f);

        // Get marker by invalid index
        REQUIRE(animation->marker(-1, &markerBegin, &markerEnd) == nullptr);

        REQUIRE(animation->segment(nullptr) == Result::Success);
    }
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie Tween", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    {
        auto animation = unique_ptr<LottieAnimation>(LottieAnimation::gen());
        REQUIRE(animation);

        auto picture = animation->picture();

        REQUIRE(animation->tweenTo(10.0f) == Result::InsufficientCondition);
        REQUIRE(animation->tween(0.5f) == Result::InsufficientCondition);

        REQUIRE(picture->load(TEST_DIR"/tween.lot") == Result::Success);

        REQUIRE(animation->tween(0.5f) == Result::InsufficientCondition);

        REQUIRE(animation->frame(5.0f) == Result::Success);
        REQUIRE(animation->tweenTo(20.0f) == Result::Success);
        REQUIRE(animation->tween(0.0f) == Result::Success);
        REQUIRE(animation->tween(0.5f) == Result::Success);
        REQUIRE(animation->tween(1.0f) == Result::Success);

        REQUIRE(animation->tweenTo(30.0f) == Result::Success);
        REQUIRE(animation->frame(10.0f) == Result::Success);
        REQUIRE(animation->tween(0.5f) == Result::InsufficientCondition);

        REQUIRE(animation->tweenTo(40.0f) == Result::Success);
        REQUIRE(animation->tween(0.0f, 10.0f, 0.5f) == Result::Success);
        REQUIRE(animation->tween(0.75f) == Result::InsufficientCondition);
    }
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie Quality", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    {
        auto animation = unique_ptr<LottieAnimation>(LottieAnimation::gen());
        REQUIRE(animation);

        auto picture = animation->picture();

        REQUIRE(animation->quality(50) == Result::InsufficientCondition);

        REQUIRE(picture->load(TEST_DIR"/test.lot") == Result::Success);

        //Set quality with minimum value
        REQUIRE(animation->quality(0) == Result::Success);

        //Set quality with default value
        REQUIRE(animation->quality(50) == Result::Success);

        //Set quality with maximum value
        REQUIRE(animation->quality(100) == Result::Success);

        //Set quality with various values
        REQUIRE(animation->quality(25) == Result::Success);
        REQUIRE(animation->quality(75) == Result::Success);

        //Set quality with invalid value (> 100)
        REQUIRE(animation->quality(101) == Result::InvalidArguments);
    }
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie Asset Resolver", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    {
        auto animation = unique_ptr<LottieAnimation>(LottieAnimation::gen());
        REQUIRE(animation);

        auto picture = animation->picture();

        auto resolver = [](Paint* p, const char* src, void* data) -> bool {
            if (p->type() == Type::Picture) {
                string resolvedPath = string(TEST_DIR) + "/test.png";
                auto ret = static_cast<Picture*>(p)->load(resolvedPath.c_str());
                return (ret == Result::Success);
            } else if (p->type() == Type::Text) {
                string fontPath = string(TEST_DIR) + "/PublicSans-Regular.ttf";
                if (Text::load(fontPath.c_str()) != Result::Success) return false;
                auto ret = static_cast<Text*>(p)->font("PublicSans-Regular");
                return (ret == Result::Success);
            }
            return false;
        };

        // Test unset resolver
        REQUIRE(picture->resolver(resolver, nullptr) == Result::Success);
        REQUIRE(picture->resolver(nullptr, nullptr) == Result::Success);

        //Resolver Test (Image and Font)
        REQUIRE(picture->resolver(resolver, nullptr) == Result::Success);
        REQUIRE(picture->load(TEST_DIR"/resolver.json") == Result::Success);
        REQUIRE(animation->frame(animation->totalFrame() * 0.5f) == Result::Success);

        //Test that setting/unsetting resolver after load
        REQUIRE(picture->resolver(resolver, nullptr) == Result::InsufficientCondition);
        REQUIRE(picture->resolver(nullptr, nullptr) == Result::InsufficientCondition);
    }
    REQUIRE(Initializer::term() == Result::Success);
}


TEST_CASE("Lottie Audio Layer", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    {
        auto animation = unique_ptr<LottieAnimation>(LottieAnimation::gen());
        REQUIRE(animation);

        auto picture = animation->picture();

        int callCount = 0;
        LottieAudioResolver received{};

        auto resolver = [&](const LottieAudioResolver& info, void*) {
            ++callCount;
            received = info;
        };

        //Negative: register resolver before loaded
        REQUIRE(animation->resolver(resolver, nullptr) == Result::InsufficientCondition);

        REQUIRE(picture->load(TEST_DIR"/audio_layer.json") == Result::Success);

        //Frame updates without a registered resolver
        REQUIRE(animation->frame(15) == Result::Success);

        //Test Audio Resolver
        REQUIRE(animation->resolver(resolver, nullptr) == Result::Success);
        REQUIRE(animation->frame(1) == Result::Success);
        REQUIRE(callCount == 1);
        REQUIRE(received.active == true);
        REQUIRE(received.offset >= 0.0f);
        REQUIRE(received.volume == Approx(100.0f).margin(0.1f));
        REQUIRE(received.embedded == false);
        REQUIRE(received.src != nullptr);
        REQUIRE(received.size == 0);
        REQUIRE(received.mimeType == nullptr);

        //Resolver should not be invoked (no state change)
        callCount = 0;
        REQUIRE(animation->frame(5) == Result::Success);
        REQUIRE(callCount == 0);

        //Test Audio Resolver firing
        REQUIRE(animation->frame(20) == Result::Success);
        REQUIRE(callCount == 1);
        REQUIRE(received.active == false);
        REQUIRE(received.src != nullptr);   //source must remain identifiable on deactivation

        //Test Audio Resolver seeks again
        REQUIRE(animation->frame(6) == Result::Success);
        REQUIRE(received.active == true);
        REQUIRE(received.offset == Approx(6.0f / 60.0f).margin(0.01f));

        //Test Audio Resolver unregistration
        REQUIRE(animation->resolver(nullptr, nullptr) == Result::Success);
        callCount = 0;
        REQUIRE(animation->frame(25) == Result::Success);
        REQUIRE(callCount == 0);
    }
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie Master Volume", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    {
        auto animation = unique_ptr<LottieAnimation>(LottieAnimation::gen());
        REQUIRE(animation);

        auto picture = animation->picture();

        float received = -1.0f;

        auto resolver = [&](const LottieAudioResolver& info, void*) {
            if (info.active) received = info.volume;
        };

        //Negative: before loaded
        REQUIRE(animation->volume(0.5f) == Result::InsufficientCondition);
        REQUIRE(animation->volume() == Approx(0.0f).margin(0.01f));

        REQUIRE(picture->load(TEST_DIR"/audio_layer.json") == Result::Success);

        REQUIRE(animation->volume() == Approx(1.0f).margin(0.01f));

        //The default master volume leaves original volume
        REQUIRE(animation->resolver(resolver, nullptr) == Result::Success);
        REQUIRE(animation->frame(1) == Result::Success);
        REQUIRE(received == Approx(100.0f).margin(0.1f));

        //The master volume scales the level
        REQUIRE(animation->volume(0.5f) == Result::Success);
        REQUIRE(animation->volume() == Approx(0.5f).margin(0.01f));
        REQUIRE(animation->frame(2) == Result::Success);
        REQUIRE(received == Approx(50.0f).margin(0.1f));

        //Silencing
        REQUIRE(animation->volume(0.0f) == Result::Success);
        REQUIRE(animation->frame(3) == Result::Success);
        REQUIRE(received == Approx(0.0f).margin(0.1f));

        //Restoring
        REQUIRE(animation->volume(1.0f) == Result::Success);
        REQUIRE(animation->frame(4) == Result::Success);
        REQUIRE(received == Approx(100.0f).margin(0.1f));
    }
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie Embedded Fonts Share", "[tvgLottie]")
{
    REQUIRE(Initializer::init() == Result::Success);
    {
        ifstream file(TEST_DIR"/embedded_font.lot", ios::binary);
        REQUIRE(file.is_open());
        string json((istreambuf_iterator<char>(file)), istreambuf_iterator<char>());
        file.close();

        auto canvas = unique_ptr<SwCanvas>(SwCanvas::gen());
        uint32_t buffer[200*200] = {};
        canvas->target(buffer, 200, 200, 200, ColorSpace::ARGB8888);

        auto first = unique_ptr<Animation>(Animation::gen());
        REQUIRE(first->picture()->load(json.c_str(), json.size(), "lottie", nullptr, true) == Result::Success);

        auto second = Animation::gen();
        REQUIRE(second->picture()->load(json.c_str(), json.size(), "lottie", nullptr, true) == Result::Success);

        //the first composition owns the font data the shared loader points at
        first.reset();

        REQUIRE(canvas->add(second->picture()) == Result::Success);
        REQUIRE(canvas->update() == Result::Success);
        REQUIRE(canvas->sync() == Result::Success);

        delete(second);
    }
    REQUIRE(Initializer::term() == Result::Success);
}

#ifdef THORVG_LOTTIE_EXPRESSIONS_SUPPORT
#ifdef THORVG_CPU_ENGINE_SUPPORT
TEST_CASE("Lottie expression reevaluates local bindings on seek", "[tvgLottie]")
{
    REQUIRE(Initializer::init(0) == Result::Success);
    {
        const char json[] = R"({"w":8,"h":1,"ip":0,"op":10,"fr":1,"layers":[
            {"ty":1,"ip":0,"op":10,"sw":1,"sh":1,"sc":"#ff0000",
             "ks":{"o":{"k":100},"p":{"k":[0,0],"x":"let x = time; var $bm_rt = [x, 0];"}}}
        ]})";
        uint32_t pixels[8] = {};
        auto canvas = SwCanvas::gen();
        REQUIRE(canvas->target(pixels, 8, 8, 1, ColorSpace::ARGB8888) == Result::Success);
        auto anim = Animation::gen();
        REQUIRE(anim->picture()->load(json, sizeof(json) - 1, "lottie", nullptr, true) == Result::Success);
        REQUIRE(canvas->add(anim->picture()) == Result::Success);
        for (int frame : {2, 6, 2}) {
            REQUIRE(anim->frame(frame) == Result::Success);
            REQUIRE(canvas->update() == Result::Success);
            REQUIRE(canvas->draw(true) == Result::Success);
            REQUIRE(canvas->sync() == Result::Success);
            for (int x = 0; x < 8; ++x) {
                REQUIRE(pixels[x] == (x == frame ? 0xffff0000u : 0u));
            }
        }
        delete (canvas);
        delete (anim);
    }
    REQUIRE(Initializer::term() == Result::Success);
}

TEST_CASE("Lottie expression collisions preserve each layer's position", "[tvgLottie]")
{
    REQUIRE(Initializer::init(0) == Result::Success);
    {
        // More distinct expressions than cache entries. Large sources also
        // exercise eviction while the interpreter reclaims heap space.
        for (size_t padding : {0u, 18000u}) {
            string json = R"({"w":80,"h":2,"ip":0,"op":4,"fr":1,"layers":[)";
            for (int i = 0; i < 80; ++i) {
                if (i) json += ',';
                json += R"({"ty":1,"ip":0,"op":4,"sw":1,"sh":1,"sc":"#ff0000","ks":{"o":{"k":100},"p":{"k":[0,0],"x":"var $bm_rt=[)";
                json += to_string(i) + ",time%2];";
                json.append(padding, ' ');
                json += R"("}}})";
            }
            json += "]}";

            uint32_t pixels[160] = {};
            auto canvas = unique_ptr<SwCanvas>(SwCanvas::gen());
            auto anim = unique_ptr<Animation>(Animation::gen());
            REQUIRE(canvas->target(pixels, 80, 80, 2, ColorSpace::ARGB8888) == Result::Success);
            REQUIRE(anim->picture()->load(json.data(), json.size(), "lottie", nullptr, true) == Result::Success);
            REQUIRE(canvas->add(anim->picture()) == Result::Success);
            for (int frame : {1, 2, 3}) {
                REQUIRE(anim->frame(frame) == Result::Success);
                REQUIRE(canvas->update() == Result::Success);
                REQUIRE(canvas->draw(true) == Result::Success);
                REQUIRE(canvas->sync() == Result::Success);
                for (int i = 0; i < 160; ++i) {
                    REQUIRE(pixels[i] == (i / 80 == frame % 2 ? 0xffff0000u : 0u));
                }
            }
        }
    }
    REQUIRE(Initializer::term() == Result::Success);
}

#endif

TEST_CASE("Lottie Expressions Thread Reuse", "[tvgLottie]")
{
    REQUIRE(Initializer::init(0) == Result::Success);
    {
        ifstream file(TEST_DIR"/test5.lot", ios::binary);
        REQUIRE(file.is_open());
        string json((istreambuf_iterator<char>(file)), istreambuf_iterator<char>());
        file.close();

        auto keep = Animation::gen();
        keep->picture()->load(json.c_str(), json.size(), "lottie+json", nullptr, true);
        for (int i = 0; i < 6; ++i) {
            std::thread t([&] {
                std::vector<uint32_t> buf(10 * 10);
                auto canvas = SwCanvas::gen();
                canvas->target(buf.data(), 10, 10, 10, ColorSpace::ARGB8888);
                auto anim = Animation::gen();
                anim->picture()->load(json.c_str(), json.size(), "lottie+json", nullptr, true);
                anim->frame(i);
                canvas->add(anim->picture());
                canvas->draw(true);
                canvas->sync();
                delete(canvas);
                delete(anim);
            });
            t.join();
        }
        delete(keep);
    }
    REQUIRE(Initializer::term() == Result::Success);
}
#endif

#endif
