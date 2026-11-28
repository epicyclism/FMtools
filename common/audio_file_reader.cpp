//
// Copyright (c) 2026 Paul Ranson, paul@epicyclism.com
//
//

#include "miniaudio.h"
#include "audio_file_reader.h"
#include "constants.h"

void monoize(std::vector<F>& buf)
{
    if (buf.size() < 2)
        return;
    auto i0 = buf.begin();
    auto i1 = i0;
    auto ie = buf.end();
    while (i1 != ie)
    {
        *i0 = *i1 + *(i1 + 1) / TWO;
        ++i0;
        i1 += 2;
    }
    buf.resize(buf.size() / 2);
}

// assume we have loads of memory...
void stereoize(std::vector<F> const& bufsrc, std::vector<F>& buf1, std::vector<F>& buf2)
{
    if (bufsrc.size() < 2)
        return;
    buf1.resize(bufsrc.size() / 2);
    buf2.resize(bufsrc.size() / 2);

    auto i0 = bufsrc.begin();
    auto i1 = buf1.begin();
    auto i2 = buf2.begin();
    auto ie = bufsrc.end();
    while (i0 != ie)
    {
        *i1 = *i0;
        ++i1;
        *i2 = *(i0 + 1);
        ++i2;
        i0 += 2;
    }
}

void keep_left(std::vector<F>& buf)
{
    if (buf.size() < 2)
        return;
    auto i0 = buf.begin();
    auto i1 = i0;
    auto ie = buf.end();
    while (i1 != ie)
    {
        *i0 = *i1;
        ++i0;
        i1 += 2;
    }
    buf.resize(buf.size() / 2);
}

void keep_right(std::vector<F>& buf)
{
    if (buf.size() < 2)
        return;
    auto i0 = buf.begin();
    auto i2 = i0 + 1;
	auto ie = buf.end() - 1;
    do
    {
        *i0 = *i2;
        ++i0;
        i2 += 2;
    }
    while (i2 != ie);
    buf.resize(buf.size() / 2);
}

std::pair<std::vector<F>, uint32_t> read_audio_file(const char* filename, uint32_t flags)
{
    std::vector<F> buf;
    uint32_t       sr;

    ma_decoder decoder;
    ma_result result;
    ma_decoder_config cfg = ma_decoder_config_init_default();
	cfg.format = ma_format_f32; // Request float output
    // Initialize decoder (auto-detect format from file extension)
    result = ma_decoder_init_file(filename, &cfg, &decoder);
    if (result != MA_SUCCESS)
        return { buf, result };

    // Get total frame count
    ma_uint64 frameCount;
    result = ma_decoder_get_length_in_pcm_frames(&decoder, &frameCount);
    if (result != MA_SUCCESS)
    {
        ma_decoder_uninit(&decoder);
        return { buf, result };
    }

    // Allocate buffer for all samples (interleaved)
    buf.resize((size_t)(frameCount* decoder.outputChannels));

    // Read PCM frames into buffer
    ma_uint64 framesRead;
    result = ma_decoder_read_pcm_frames(&decoder, buf.data(), frameCount, &framesRead);
    if (framesRead != frameCount)
    {
        buf.clear();
        ma_decoder_uninit(&decoder);
        return { buf, result };
    }

    if (decoder.outputChannels > 1)
    {
        switch (flags)
        {
        case AUDIO_FILE_MONO:
            // make mono
            monoize(buf);
            break;
        case AUDIO_FILE_STEREO:
            // do nothing, assume caller wants both channels interleaved
            break;
        case AUDIO_FILE_LEFT:
            // keep left
            keep_left(buf);
            break;
        case AUDIO_FILE_RIGHT:
            // keep right
            keep_right(buf);
            break;
        default:
            // can't happen
            break;
        }
    }

    sr = decoder.outputSampleRate;
    ma_decoder_uninit(&decoder);
    return { buf, sr };
}

std::pair<std::vector<F>, uint32_t> read_raw_file(const char* filename, uint32_t flags)
{
    std::vector<F> buf;
    mem_map_file<F> mmf(filename);
    if (!mmf)
        return { buf, MA_INVALID_FILE };
    buf = std::vector<F>(mmf.ptr(), mmf.ptr() + mmf.length());
    switch (flags)
    {
    case AUDIO_FILE_MONO:
    case AUDIO_FILE_STEREO:
        // do nothing, we don't know if it's mono or not, but we can treat it as mono
        break;
    case AUDIO_FILE_LEFT:
        keep_left(buf);
        break;
    case AUDIO_FILE_RIGHT:
        keep_right(buf);
        break;
    }
    return { buf, 0 };
}

// returns separated left and right channels.
std::tuple<std::vector<F>, std::vector<F>, uint32_t> read_audio_file_stereo(const char* filename)
{
    std::vector<F> bufsrc;
    std::vector<F> buf1;
    std::vector<F> buf2;
    uint32_t       sr;

    ma_decoder decoder;
    ma_result result;
    ma_decoder_config cfg = ma_decoder_config_init_default();
	cfg.format = ma_format_f32; // Request float output
    // Initialize decoder (auto-detect format from file extension)
    result = ma_decoder_init_file(filename, &cfg, &decoder);
    if (result != MA_SUCCESS)
        return { buf1, buf2, result };
    if (decoder.outputChannels != 2)
        return { buf1, buf2, MA_INVALID_FILE };

    // Get total frame count
    ma_uint64 frameCount;
    result = ma_decoder_get_length_in_pcm_frames(&decoder, &frameCount);
    if (result != MA_SUCCESS)
    {
        ma_decoder_uninit(&decoder);
        return { buf1, buf2, result };
    }

    // Allocate buffer for all samples (interleaved)
    bufsrc.resize((size_t)(frameCount* decoder.outputChannels));

    // Read PCM frames into buffer
    ma_uint64 framesRead;
    result = ma_decoder_read_pcm_frames(&decoder, bufsrc.data(), frameCount, &framesRead);
    if (framesRead != frameCount)
    {
        ma_decoder_uninit(&decoder);
        return { buf1, buf2, result };
    }

    stereoize(bufsrc, buf1, buf2);

    sr = decoder.outputSampleRate;
    ma_decoder_uninit(&decoder);

    return { buf1, buf2, sr };
}

std::tuple<std::vector<F>, std::vector<F>, uint32_t> read_raw_file_stereo(const char* filename)
{
    std::vector<F> buf1;
    std::vector<F> buf2;
    mem_map_file<F> mmf(filename);
    if (!mmf)
        return { buf1, buf2, MA_INVALID_FILE };
    if(mmf.length() % 2 != 0)
        return { buf1, buf2, MA_INVALID_FILE };
    buf1.resize(mmf.length() / 2);
    buf2.resize(mmf.length() / 2);
    auto o1 = buf1.begin();
    auto o2 = buf2.begin();
    auto i = mmf.ptr();
    auto ie = mmf.ptr() + mmf.length();
    while (i != ie)
    {
        *o1++ = *i++;
        *o2++ = *i++;
    }
    return { buf1, buf2, 0 };
}