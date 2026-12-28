#include "IntegratedDemonlist.hpp"
#include <jasmine/web.hpp>

using namespace geode::prelude;

std::vector<IDListDemon> IntegratedDemonlist::ncdl;
std::vector<IDDemonPack> IntegratedDemonlist::aredlPacks;
std::vector<IDListDemon> IntegratedDemonlist::pemonlist;
bool IntegratedDemonlist::ncdlLoaded = false;
bool IntegratedDemonlist::pemonlistLoaded = false;

namespace {
    bool readInt(matjson::Value& value, std::initializer_list<const char*> keys, int& out) {
        for (auto key : keys) {
            auto result = value.get<int>(key);
            if (result.isOk()) {
                out = result.unwrap();
                return true;
            }
        }
        return false;
    }

    bool readString(matjson::Value& value, std::initializer_list<const char*> keys, std::string& out) {
        for (auto key : keys) {
            auto result = value.get<std::string>(key);
            if (result.isOk()) {
                out = result.unwrap();
                return true;
            }
        }
        return false;
    }

    std::vector<IDListDemon> parseNCDL(web::WebResponse& response) {
        std::vector<matjson::Value> levels = jasmine::web::getArray(response);
        if (levels.empty()) levels = jasmine::web::getArray(response, "data");
        if (levels.empty()) levels = jasmine::web::getArray(response, "levels");
        if (levels.empty()) levels = jasmine::web::getArray(response, "data.levels");
        if (levels.empty()) levels = jasmine::web::getArray(response, "list");
        if (levels.empty()) levels = jasmine::web::getArray(response, "basic_list");
        if (levels.empty()) levels = jasmine::web::getArray(response, "items");

        std::vector<IDListDemon> result;
        for (auto& level : levels) {
            int id = 0;
            int position = 0;
            std::string name;
            if (!readInt(level, { "level_id", "id", "gd_id", "gd_level_id", "levelID", "gdLevelID" }, id)) continue;
            if (!readInt(level, { "placement", "position", "rank", "list_position", "rank_position" }, position)) continue;
            if (!readString(level, { "name", "level_name", "title", "levelName" }, name)) continue;
            if (id <= 0 || position <= 0 || name.empty()) continue;
            result.emplace_back(id, position, std::move(name));
        }

        std::ranges::sort(result, {}, &IDListDemon::position);
        return result;
    }
}

void IntegratedDemonlist::loadNCDL(TaskHolder<web::WebResponse>& listener, Function<void()> success, CopyableFunction<void(int)> failure) {
    // The NCDL exposes a lightweight list endpoint. Try /basic_list first;
    // /list is kept as a fallback for API deployments that expose the full list there.
    listener.spawn(
        web::WebRequest().get("https://api.ninecirclesdemonlist.com/basic_list"),
        [&listener, failure = std::move(failure), success = std::move(success)](web::WebResponse res) mutable {
            auto parsed = res.ok() ? parseNCDL(res) : std::vector<IDListDemon>{};
            if (!parsed.empty()) {
                ncdl = std::move(parsed);
                ncdlLoaded = true;
                return success();
            }

            auto firstCode = res.code();
            listener.spawn(
                web::WebRequest().get("https://api.ninecirclesdemonlist.com/list"),
                [failure = std::move(failure), success = std::move(success), firstCode](web::WebResponse fallback) mutable {
                    if (!fallback.ok()) return failure(fallback.code() ? fallback.code() : firstCode);
                    auto parsedFallback = parseNCDL(fallback);
                    if (parsedFallback.empty()) return failure(fallback.code() ? fallback.code() : firstCode);
                    ncdl = std::move(parsedFallback);
                    ncdlLoaded = true;
                    success();
                }
            );
        }
    );
}

void IntegratedDemonlist::loadAREDLPacks(TaskHolder<web::WebResponse>& listener, Function<void()> success, CopyableFunction<void(int)> failure) {
    listener.spawn(
        web::WebRequest().get("https://api.aredl.net/v2/api/aredl/pack-tiers"),
        [failure = std::move(failure), success = std::move(success)](web::WebResponse res) mutable {
            if (!res.ok()) return failure(res.code());

            aredlPacks.clear();

            for (auto& tier : jasmine::web::getArray(res)) {
                auto placement = tier.get<int>("placement");
                if (!placement.isOk()) continue;

                auto tierName = tier.get<std::string>("name");
                if (!tierName.isOk()) continue;

                auto packs = tier.get<std::vector<matjson::Value>>("packs");
                if (!packs.isOk()) continue;

                for (auto& pack : packs.unwrap()) {
                    auto levelsRes = pack.get<std::vector<matjson::Value>>("levels");
                    if (!levelsRes.isOk()) continue;

                    auto name = pack.get<std::string>("name");
                    if (!name.isOk()) continue;

                    auto points = pack.get<double>("points");
                    if (!points.isOk()) continue;

                    std::vector<int> levels;
                    auto packValid = true;
                    for (auto& level : levelsRes.unwrap()) {
                        auto id = level.get<int>("level_id");
                        if (id.isOk()) levels.push_back(id.unwrap());
                        else {
                            packValid = false;
                            break;
                        }
                    }
                    if (!packValid) continue;

                    IDDemonPack demonPack(
                        std::move(name).unwrap(), tierName.unwrap(),
                        std::move(levels), points.unwrap(), placement.unwrap()
                    );

                    aredlPacks.insert(std::ranges::upper_bound(aredlPacks, demonPack, [](const IDDemonPack& a, const IDDemonPack& b) {
                        return a.tier == b.tier ? a.points == b.points ? a.name < b.name : a.points < b.points : a.tier < b.tier;
                    }), std::move(demonPack));
                }
            }

            success();
        }
    );
}

void IntegratedDemonlist::loadPemonlist(TaskHolder<web::WebResponse>& listener, Function<void()> success, CopyableFunction<void(int)> failure) {
    listener.spawn(
        web::WebRequest().get("https://pemonlist.com/api/list?limit=150&version=2"),
        [failure = std::move(failure), success = std::move(success)](web::WebResponse res) mutable {
            if (!res.ok()) return failure(res.code());

            pemonlistLoaded = true;
            pemonlist.clear();

            for (auto& level : jasmine::web::getArray(res, "data")) {
                auto id = level.get<int>("level_id");
                if (!id.isOk()) continue;

                auto position = level.get<int>("placement");
                if (!position.isOk()) continue;

                auto name = level.get<std::string>("name");
                if (!name.isOk()) continue;

                IDListDemon demon(id.unwrap(), position.unwrap(), std::move(name).unwrap());

                pemonlist.insert(std::ranges::upper_bound(pemonlist, demon, [](const IDListDemon& a, const IDListDemon& b) {
                    return a.position < b.position;
                }), std::move(demon));
            }

            success();
        }
    );
}
