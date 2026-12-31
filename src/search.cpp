#include <string>
#include <string_view>
#include <vector>
#include <filesystem>
#include <system_error>

#include "gcesfa/search/search.hpp"
#include "gcesfa/logger.hpp"

namespace fs = std::filesystem;

namespace gcesfa::search {

void search(
    const SearchConfig& config,
    const esfa::interface::Registry& registry,
    const std::filesystem::path& dir,
    std::vector<esfa::interface::AssetMeta>& out)
{
    gcesfa::log(gcesfa::LogLevel::Info, "[search] Starting search in: %s\n", dir.string().c_str());

    std::error_code ec;
    if (!fs::exists(dir, ec) || ec) {
        gcesfa::log(gcesfa::LogLevel::Error, "[search] Directory does not exist: %s\n", dir.string().c_str());
        return;
    }

    if (!fs::is_directory(dir, ec) || ec) {
        gcesfa::log(gcesfa::LogLevel::Error, "[search] Not a directory: %s\n", dir.string().c_str());
        return;
    }

    fs::directory_options options = fs::directory_options::skip_permission_denied;
    auto iter = fs::recursive_directory_iterator(dir, options, ec);
    const auto end = fs::recursive_directory_iterator();

    for (; iter != end && !ec; iter.increment(ec)) {
        const auto& entry = *iter;

        const auto& path = entry.path();
        auto u8 = path.u8string();
        std::string pathStr(reinterpret_cast<const char*>(u8.data()), u8.size());
        std::string_view pathView(pathStr);

        if (config.exclude && config.exclude(pathView)) {
            if (entry.is_directory(ec) && !ec) {
                iter.disable_recursion_pending();
            }
            continue;
        }

        if (!entry.is_regular_file(ec) || ec) {
            continue;
        }

        std::string id;
        bool matched = false;

        if (config.match) {
            matchResult res = config.match(pathView);
            if (res.first) {
                id = std::move(res.second);
                matched = true;
            }
        }

        if (!matched) {
            auto dotPos = pathView.rfind('.');
            auto slashPos = pathView.find_last_of("/\\");

            if (dotPos != std::string_view::npos && (slashPos == std::string_view::npos || dotPos > slashPos)) {
                std::string_view ext = pathView.substr(dotPos + 1);
                if (!ext.empty()) {
                    id = std::string(ext);
                }
            }
        }

        if (id.empty()) {
            continue;
        }

        if (!registry.ContainsReader(id)) {
            continue;
        }
        uintmax_t sz = entry.file_size(ec);
        if (ec) {
            continue;
        }

        esfa::interface::AssetMeta meta;
        meta.sourceFile = path;
        meta.name = std::move(id);
        meta.offset = 0;
        meta.size = static_cast<uint32_t>(sz);

        gcesfa::log(gcesfa::LogLevel::Debug, "[GCESFA] Matched file %s with type %s\n", pathStr.c_str(), meta.name.c_str());

        out.push_back(std::move(meta));
    }

    gcesfa::log(gcesfa::LogLevel::Info, "[GCESFA] Finished search. Found %zu asset(s) to swap.\n", out.size());
}

}
