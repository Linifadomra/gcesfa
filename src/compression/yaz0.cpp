#include <stdexcept>

#include "gcesfa/compression/yaz0.hpp"

namespace {

constexpr std::size_t kHeaderSize = 0x10;

uint32_t ReadBE32(const uint8_t* p)
{
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
            static_cast<uint32_t>(p[3]);
}

} // namespace

namespace gcesfa::compression {

bool IsYaz0(const std::vector<uint8_t>& data)
{
    return data.size() >= kHeaderSize &&
           data[0] == 'Y' && data[1] == 'a' && data[2] == 'z' && data[3] == '0';
}

uint32_t Yaz0DecompressedSize(const std::vector<uint8_t>& data)
{
    if (!IsYaz0(data))
    {
        throw std::runtime_error("Yaz0Decompres: not a Yaz0 stream");
    }

    return ReadBE32(data.data() + 4);
}

std::vector<uint8_t> Yaz0Decompress(const std::vector<uint8_t>& data)
{
    if (!IsYaz0(data))
    {
        throw std::runtime_error("Yaz0Decompres: not a Yaz0 stream");
    }

    const uint32_t outSize = ReadBE32(data.data() + 4);

    std::vector<uint8_t> out;
    out.resize(outSize);

    std::size_t src = kHeaderSize;
    std::size_t dst = 0;
    uint8_t codeBits = 0;
    uint8_t code = 0;

    while (dst < outSize)
    {
        if (codeBits == 0)
        {
            if (src >= data.size())
            {
                throw std::runtime_error("Yaz0Decompres: truncated group header");
            }

            code = data[src++];
            codeBits = 8;
        }

        if (code & 0x80)
        {
            if (src >= data.size())
            {
                throw std::runtime_error("Yaz0Decompres: truncated literal");
            }

            out[dst++] = data[src++];
        }
        else
        {
            if (src + 1 >= data.size())
            {
                throw std::runtime_error("Yaz0Decompres: truncated back reference");
            }

            const uint8_t high = data[src++];
            const uint8_t low = data[src++];
            const std::size_t distance =
                (static_cast<std::size_t>(high & 0x0F) << 8 | low) + 1;

            std::size_t count = high >> 4;

            if (count == 0)
            {
                if (src >= data.size())
                {
                    throw std::runtime_error("Yaz0Decompres: truncated run length");
                }

                count = static_cast<std::size_t>(data[src++]) + 0x12;
            }
            else
            {
                count += 2;
            }

            if (distance > dst)
            {
                throw std::runtime_error("Yaz0Decompres: back reference precedes output");
            }

            std::size_t back = dst - distance;

            for (std::size_t i = 0; i < count && dst < outSize; ++i)
            {
                out[dst++] = out[back++];
            }
        }

        code <<= 1;
        codeBits--;
    }

    return out;
}

} // namespace gcesfa::compression
