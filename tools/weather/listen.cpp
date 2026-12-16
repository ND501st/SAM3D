// Offline listening study. Uses the same mono recordings, generators and level curves as
// Unreal, with a small equal-power stereo monitor for a rotating listener.
#include "WeatherRecordings.h"
#include <cstdio>
#include <fstream>
#include <vector>
#include <string>
#include <cassert>
using namespace PannoniaSound;

namespace {
void Check() {
    Site s;
    s.wind = 9; s.temperature = 19; s.sun = .15f; s.wood = 1;
    const auto day = Balance(s);
    assert(day[Birds].gain > .05f && !day[Insects].gain && !day[Showers].gain);
    s.sun = -.25f;
    assert(Balance(s)[Insects].gain > 0 && !Balance(s)[Birds].gain);
    s.rain = 19; s.wet = 1;
    const auto rain = Balance(s);
    assert(!rain[Birds].gain && !rain[Insects].gain && !rain[Shelter].gain);
    s.roof = 1; s.shelter = .75f;
    const auto inside = Balance(s);
    assert(inside[Showers].gain < rain[Showers].gain * .25f && inside[Shelter].gain > .35f);
    s.rain = 0; s.water = 1;
    const auto after = Balance(s);
    assert(after[Drips].gain > 0 && !after[Spatter].gain && after[Bank].gain > 0);
    s.roof = 0; s.shelter = 0; s.motion = 16;
    assert(!Balance(s)[Spray].gain);
    s.pavement = 1;
    assert(Balance(s)[Spray].gain > .1f);
    s.height = 110;
    assert(!Balance(s)[Drips].gain && !Balance(s)[Bank].gain && !Balance(s)[Spray].gain);
    for (int i = 0; i < Layers; ++i) {
        Voice a{Layer(i)}, b{Layer(i)};
        float peak = 0;
        for (int j = 0; j < Rate * 6; ++j) {
            const Level level{.45f,1,1};
            const float v = a.Next(level);
            assert(v == b.Next(level) && std::isfinite(v));
            peak = std::max(peak,std::abs(v));
        }
        assert(peak > .01f && peak < 1.f);
        for (int j = 0; j < Rate * 2; ++j) assert(std::abs(a.Next({})) < 1.f);
        assert(std::abs(a.Next({})) < .0001f);
    }
}

void WriteWave(const std::string& path, const std::vector<std::int16_t>& audio) {
    std::ofstream out(path, std::ios::binary);
    const auto bits = [&](std::uint32_t word, int bytes = 4) {
        for (int i = 0; i < bytes; ++i) out.put(char((word >> (i*8)) & 255));
    };
    const auto size = std::uint32_t(audio.size() * 2);
    out.write("RIFF",4); bits(36+size); out.write("WAVEfmt ",8); bits(16);
    bits(1,2); bits(2,2); bits(Rate); bits(Rate * 4); bits(4,2); bits(16,2);
    out.write("data",4); bits(size);
    for (const auto sample : audio) bits(std::uint16_t(sample),2);
    out.close();
    assert(out);
}

Recordings LoadLibrary() {
    Recordings library;
    for (int i = 0; i < TakeCount; ++i) {
        std::ifstream file(std::string("data/weather/recordings/") + Files[i], std::ios::binary);
        std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>(file), {});
        library.clips[i] = Decode(bytes.data(),bytes.size());
        assert(library.clips[i] && "Missing weather PCM. Check Git LFS.");
        assert(!Decode(bytes.data(),bytes.size()-2));
        bytes[24] ^= 1;
        assert(!Decode(bytes.data(),bytes.size()));
        const auto& clip = *library.clips[i];
        int peak = 0;
        for (auto sample : clip) peak = std::max(peak,std::abs(int(sample)));
        assert(peak > 12000 && peak < 32000);
        if (i < Canopy) {
            assert(clip.front() == 0 && clip.back() == 0);
            Samples nearPcm(clip.size()), farPcm(clip.size());
            RenderThunder(library.clips[i],123,1000.,nearPcm.data());
            RenderThunder(library.clips[i],123,8000.,farPcm.data());
            const auto changes = [](const Samples& pcm) {
                double total = 0;
                for (std::size_t k = 1; k < pcm.size(); ++k)
                    total += std::abs(pcm[k] - pcm[k-1]);
                return total;
            };
            assert(changes(nearPcm) > changes(farPcm) && changes(farPcm) > 0.);
        } else assert(std::abs(clip.front()-clip.back()) < 2048);
    }
    Recordings test;
    assert(test.Choose(613,1800) == -1 && !test.Loop(Leaves));
    test.clips[Peal] = library.clips[Peal];
    assert(test.Choose(0,900) == Peal && test.Choose(1,900) == Peal);
    assert(test.Choose(0,9000) == -1);
    test = library;
    for (double metres : {500., 2200., 3600., 8000.}) {
        for (unsigned seed = 1; seed < 100; ++seed) {
            const int previous = test.previous;
            const int next = test.Choose(seed,metres);
            assert(next != previous && next >= 0 && next < Canopy);
            if (metres < 1800.) assert(next <= Peal);
            if (metres > 4000.) assert(next >= Roll);
        }
    }
    for (Layer layer : {Leaves, Showers}) {
        Voice live(layer), procedural(layer);
        const auto loop = library.Loop(layer);
        live.SetLoop(loop);
        double delta = 0;
        for (std::size_t i = 0; i < 2 * loop->size(); ++i) {
            const Level level{.54f,1,1};
            float v = live.Next(level);
            assert(std::abs(v) < 1.f);
            delta += std::abs(v - procedural.Next(level));
        }
        assert(delta > 100);
    }
    return library;
}

void Render(int example, const std::string& name, const Recordings& library) {
    const bool distant = example == 6;
    const int Duration = distant ? 18 : 14;
    const double metres = distant ? 5400. : 1800.;
    const Clip take = example == 7 ? nullptr : library.clips[distant ? Roll : Crack];
    std::vector<Voice> voices;
    for (int j = 0; j < Layers; ++j) {
        voices.emplace_back(Layer(j));
        voices.back().SetLoop(library.Loop(Layer(j)));
    }
    std::vector<std::int16_t> thunder(ThunderLength(take));
    RenderThunder(take,613,metres,thunder.data());
    std::vector<std::int16_t> pcm;
    float peak = 0;
    double energy = 0, side = 0;
    const float angle[Layers] = {0,1.9f,1.15f,-.82f,1.31f,0,1.15f,-1.32f,1.15f,-1.57f,2.9f};
    for (int frame = 0; frame < Duration * Rate; ++frame) {
        const float t = float(frame) / Rate;
        Site s;
        s.temperature = 16; s.sun = .22f; s.height = 1.7f;
        if (example == 0) { s.wood = .45f; s.wind = 8.f + 4.f * std::sin(t * .9f); }
        if (example == 1 || example == 2 || example == 7) {
            s.rain = 16.f; s.wet = 1; s.wind = 7; s.wood = .65f;
            if (example == 2 && t > 4.f && t < 10.f) { s.roof = 1; s.shelter = .75f; }
        }
        if (distant) { s.wind = 3; s.wood = .25f; s.sun = -.04f; }
        if (example == 3) { s.wood = .92f; s.wind = 1.25f; s.soil = .83f; s.wet = .57f; s.sun = .02f; }
        if (example == 4) { s.wood = .40f; s.water = .9f; s.wind = 2.f; s.sun = -.18f; s.temperature = 19; }
        if (example == 5) { s.motion = 16; s.pavement = 1; s.wind = 4.f; s.rain = 3.3f; s.wet = .75f;
            s.water = Unit(1.f - std::abs(t - 4.f)*.5f); s.wood = Unit((t-7.f)*.65f); }
        const auto mix = Balance(s);
        const float yaw = example == 0 ? (t/Duration - .5f) * Tau : 0;
        float l = 0, r = 0;
        const auto place = [&](float v, float bearing) {
            const float pan = std::sin(bearing - yaw) * .9f;
            l += v * std::sqrt(.5f * (1.f - pan));
            r += v * std::sqrt(.5f * (1.f + pan));
        };
        for (int j = 0; j < Layers; ++j) place(.43f * voices[j].Next(mix[j]), angle[j]);
        const int i = frame - Rate * (distant ? 2 : 5);
        if ((example == 1 || example >= 6) && i >= 0 && i < int(thunder.size()))
            place(float(thunder[i]) / 32768.f * .76f / float(1. + metres / 4000.), distant ? .95f : -.79f);
        const float fade = Unit(std::min(t,Duration-t)*3.f);
        l *= fade; r *= fade;
        energy += l*l + r*r;
        side += (l-r)*(l-r);
        peak = std::max(peak,std::max(std::abs(l),std::abs(r)));
        pcm.push_back(std::int16_t(32767.f * std::clamp(l,-1.f,1.f)));
        pcm.push_back(std::int16_t(32767.f * std::clamp(r,-1.f,1.f)));
    }
    std::printf("%s peak %.3f RMS %.2f dBFS side %.3f\n", name.c_str(),peak,
                10. * std::log10(energy / double(pcm.size())),side / energy);
    assert(peak < .96f && energy > 1. && side > .005 * energy);
    WriteWave("out/Pannonia-Sound/" + name + ".wav", pcm);
}
} // namespace

int main() {
    Check();
    const auto library = LoadLibrary();
    int i = 0;
    for (const auto* scene : {"wind", "storm", "shelter", "woodland", "river", "drive", "distant", "synthetic"})
        Render(i++,scene,library);
}
