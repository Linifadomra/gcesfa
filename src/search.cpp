#include <string>
#include <vector>
#include <filesystem>

#include "gcesfa/search/search.hpp"

namespace fs = std::filesystem;

namespace gcesfa::search {

void search(
    const SearchConfig& config,
    const esfa::interface::Registry& registry, 
    const std::string& dir, 
    std::vector<esfa::interface::AssetMeta>& out) 
{
    if (!fs::exists(dir) || !fs::is_directory(dir)) return;

    for (const auto& entry : fs::recursive_directory_iterator(dir)) {
        auto path = entry.path();
        if (fs::is_regular_file(path)) {
            std::string id = path
                .extension()
                .string()
                .substr(1);
            
            if (!registry.getReaders().contains(id)) return;
            if (!config.match) return;

            auto res = config.match(path);
            if (!res.first) return;

            id = res.second; // e.g. bin:foo_bar

            esfa::interface::AssetMeta meta;
            meta.sourceFile = path;
            meta.name = id;
            meta.offset = 0;
            meta.size = fs::file_size(path);
            out.push_back(meta);
        }
    }
}

}
