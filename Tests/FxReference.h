// Offline stereo float renders for matched-input audio regression measurements.
#pragma once
#include <filesystem>

static int renderFxReferences(const std::filesystem::path& directory)
{
    constexpr int rate = 48000, count = rate * 6;
    std::filesystem::create_directories(directory);
    auto save = [&](const std::string& name, const auto& left, const auto& right)
    {
        std::ofstream out(directory / (name + ".f32"), std::ios::binary);
        for (int i = 0; i < count; ++i)
        {
            const float frame[] { left[i], right[i] };
            out.write(reinterpret_cast<const char*>(frame), sizeof frame);
        }
        return out.good();
    };
    for (const std::string sound : {"impulse", "snare", "tom", "tone", "kick", "hat", "kit"})
    {
        std::vector<float> input(count), scratch(count);
        if (sound == "impulse") input[0] = 1;
        else if (sound == "tone")
            for (int i = 0; i < rate; ++i) input[i] = 0.22f * std::sin(6.2831853 * 220 * i / rate);
        else if (sound == "kick")
        {
            Drum808 drum(controls808()); drum.prepare(rate); drum.update();
            drum.hit(tr808::Voice::BD, 100); drum.render(input.data(), scratch.data(), count);
        }
        else
        {
            Drum909 drum(controls909()); drum.prepare(rate); drum.update();
            for (auto voice : {tr909::Voice::SD, tr909::Voice::HT, tr909::Voice::CH})
                if (sound == "kit" || (sound == "snare" && voice == tr909::Voice::SD)
                    || (sound == "tom" && voice == tr909::Voice::HT) || (sound == "hat" && voice == tr909::Voice::CH))
                    drum.hit(voice, 100);
            drum.render(input.data(), scratch.data(), count);
        }
        if (!save(sound + "-dry", input, input)) return 1;
        std::vector<float> left(count), right(input);
        Flanger fl; fl.prepare(rate); fl.process(left.data(), right.data(), count, 0.75f, 0.4f);
        if (!save(sound + "-fl", left, right)) return 1;
        if (sound == "kick" || sound == "hat" || sound == "kit") continue;
        for (float decay : {0.f, 0.55f, 1.f})
        {
            SpringReverb spring; spring.prepare(rate);
            const int initial = spring.impulseSamples();
            const float pre = EffectSettings{}.springPre;
            float silence[256]{}, l[256]{}, r[256]{};
            const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(5);
            while (decay != 0.55f && initial == spring.impulseSamples())
            {
                spring.process(silence, l, r, 256, decay, 0.5f, pre);
                if (std::chrono::steady_clock::now() > limit) return 2;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            // Allow JUCE's old/new convolution-engine crossfade to finish on silence.
            for (int i = 0; i < 32; ++i) spring.process(silence, l, r, 256, decay, 0.5f, pre);
            spring.clear();
            std::fill(left.begin(), left.end(), 0.f); std::fill(right.begin(), right.end(), 0.f);
            for (int i = 0; i < count; i += 127)
                spring.process(input.data()+i, left.data()+i, right.data()+i, std::min(127,count-i), decay, 0.5f, pre);
            if (!save(sound + "-spring-" + std::to_string(std::lround(decay*100)), left, right)) return 1;
        }
    }
    return 0;
}
