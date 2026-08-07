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
    printf("[search] Starting search in: %s\n", dir.c_str());

    if (!fs::exists(dir)) {
        printf("[search] Directory does not exist: %s\n", dir.c_str());
        return;
    }

    if (!fs::is_directory(dir)) {
        printf("[search] Not a directory: %s\n", dir.c_str());
        return;
    }

    for (const auto& entry : fs::recursive_directory_iterator(dir)) {
        const auto path = entry.path();

        if (!fs::is_regular_file(path)) {
            continue;
        }

        printf("\n[search] Found file: %s\n", path.string().c_str());

        std::string id;
        bool matched = false;

        if (config.match) {
            printf("[search] Trying match()...\n");

            matchResult res = config.match(path);

            printf("[search] match() returned: %s", res.first ? "MATCH" : "NO MATCH");

            if (res.first) {
                id = res.second;
                matched = true;

                printf(" -> id = \"%s\"\n", id.c_str());
            } else {
                printf("\n");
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

            printf("[search] Using extension fallback: \"%s\"\n", id.c_str());
        }

        if (id.empty()) {
            printf("[search] No asset ID found, skipping: %s\n",
                   path.string().c_str());
            continue;
        }

        printf("[search] Checking registry for reader: \"%s\"\n", id.c_str());

        if (!registry.ContainsReader(id)) {
            printf("[search] No reader found for \"%s\", skipping file.\n",
                   id.c_str());
            continue;
        }

        printf("[search] Reader found for \"%s\"\n", id.c_str());

        esfa::interface::AssetMeta meta;
        meta.sourceFile = path;
        meta.name = id;
        meta.offset = 0;
        meta.size = fs::file_size(path);

        out.push_back(meta);

        printf("[search] Added asset: name=\"%s\", size=%llu, file=\"%s\"\n",
               meta.name.c_str(),
               static_cast<unsigned long long>(meta.size),
               meta.sourceFile.string().c_str());
    }

    printf("\n[search] Finished. Found %zu assets.\n", out.size());
}

}
