#include <string>
#include <vector>
#include <filesystem>

#include "gcesfa/search/search.hpp"
#include "gcesfa/logger.hpp"

namespace fs = std::filesystem;

namespace gcesfa::search {

void search(
    const SearchConfig& config,
    const esfa::interface::Registry& registry,
    const std::string& dir,
    std::vector<esfa::interface::AssetMeta>& out)
{
    gcesfa::log(gcesfa::LogLevel::Info, "[search] Starting search in: %s\n", dir.c_str());

    if (!fs::exists(dir)) {
        gcesfa::log(gcesfa::LogLevel::Error, "[search] Directory does not exist: %s\n", dir.c_str());
        return;
    }

    if (!fs::is_directory(dir)) {
        gcesfa::log(gcesfa::LogLevel::Error, "[search] Not a directory: %s\n", dir.c_str());
        return;
    }

    for (const auto& entry : fs::recursive_directory_iterator(dir)) {
        const auto path = entry.path();

        if (!fs::is_regular_file(path)) {
            continue;
        }

        std::string id;
        bool matched = false;

        if (config.match) {
            matchResult res = config.match(path);
            if (res.first) {
                id = res.second;
                matched = true;
            }
        }

        if (!matched) {
            id = path.extension().string();

            if (!id.empty() && id[0] == '/') {
                id.erase(0, 1);
            }

            if (!id.empty() && id[0] == '.') {
                id.erase(0, 1);
            }
        }

        if (id.empty()) {
            continue;
        }

        if (!registry.ContainsReader(id)) {
            continue;
        }

        esfa::interface::AssetMeta meta;
        meta.sourceFile = path;
        meta.name = id;
        meta.offset = 0;
        meta.size = static_cast<uint32_t>(fs::file_size(path));
        gcesfa::log(gcesfa::LogLevel::Debug, "[GCESFA] Matched file %s with type %s\n", path.string().c_str(), id.c_str());

        out.push_back(meta);
    }

    gcesfa::log(gcesfa::LogLevel::Info, "[GCESFA] Finished search. Found %zu asset(s) to swap.\n", out.size());
}

}
