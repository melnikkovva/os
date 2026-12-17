#include <algorithm>
#include <stdexcept>
#include <cstdint>
#include <vector>

inline uint64_t SimulateOpt(const std::vector<uint32_t>& pages, size_t frames)
{
    if (frames == 0)
    {
        throw std::invalid_argument("frames must be > 0");
    }

    std::vector<uint32_t> memory;
    uint64_t misses = 0;

    for (size_t i = 0; i < pages.size(); i++)
    {
        if (std::find(memory.begin(), memory.end(), pages[i]) != memory.end())
        {
            continue;
        }

        misses++;
        if (memory.size() < frames)
        {
            memory.push_back(pages[i]);
            continue;
        }

        size_t victim = 0;
        size_t farthest = 0;
        for (size_t j = 0; j < memory.size(); j++)
        {
            size_t next = pages.size(); 
            for (size_t k = i + 1; k < pages.size(); k++)
            {
                if (pages[k] == memory[j])
                {
                    next = k;
                    break;
                }
            }
            if (next > farthest)
            {
                farthest = next;
                victim = j;
            }
        }
        memory[victim] = pages[i];
    }
    return misses;
}