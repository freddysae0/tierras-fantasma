#include "game/systems/s22_worldgen/blueprint.hpp"

#include <algorithm>
#include <cmath>

namespace tf::worldgen {

namespace {

// UTF-8 text to characters: the legend may use any symbol.
std::vector<std::string> characters(const std::string& text) {
    std::vector<std::string> out;
    for (std::size_t i = 0; i < text.size();) {
        const auto byte = static_cast<unsigned char>(text[i]);
        std::size_t length = byte < 0x80 ? 1 : byte < 0xE0 ? 2 : byte < 0xF0 ? 3 : 4;
        length = std::min(length, text.size() - i);
        out.push_back(text.substr(i, length));
        i += length;
    }
    return out;
}

struct Symbol {
    std::optional<std::uint8_t> terrain;
    const ObjectType* object = nullptr;
    std::string mark;
};

class Parser {
public:
    Parser(const TerrainCatalog& terrain, const ObjectTypes& objects, std::string& error)
        : terrain_(terrain), objects_(objects), error_(error) {}

    std::optional<Blueprint> run(const nlohmann::json& json) {
        out_.name = json.value("name", std::string());
        foundation_ = terrain_.find("foundation");
        if (!foundation_) return fail("terrain \"foundation\" is missing");
        if (!read_legend(json) || !read_rows(json) || !read_lists(json)) return std::nullopt;
        for (const auto& [type, x, y] : bases_) {
            if (!paint_footprint(*type, x, y)) return std::nullopt;
        }
        return std::move(out_);
    }

private:
    std::nullopt_t fail(const std::string& reason) {
        error_ = out_.name + ": " + reason;
        return std::nullopt;
    }

    const ObjectType* object_type(const std::string& code) {
        const auto it = objects_.find(code);
        if (it != objects_.end()) return &it->second;
        fail("unknown object \"" + code + "\"");
        return nullptr;
    }

    bool read_legend(const nlohmann::json& json) {
        legend_[" "] = {};
        for (const auto& [key, value] : json.at("legend").items()) {
            Symbol symbol;
            if (value.contains("terrain")) {
                const auto code = value["terrain"].get<std::string>();
                symbol.terrain = terrain_.find(code);
                if (!symbol.terrain) return fail("unknown terrain \"" + code + "\""), false;
            }
            if (value.contains("object")) {
                symbol.object = object_type(value["object"].get<std::string>());
                if (!symbol.object) return false;
            }
            symbol.mark = value.value("mark", std::string());
            legend_[key] = symbol;
        }
        return true;
    }

    bool read_rows(const nlohmann::json& json) {
        std::vector<std::vector<std::string>> rows;
        for (const auto& row : json.at("rows")) rows.push_back(characters(row.get<std::string>()));
        out_.height = static_cast<int>(rows.size());
        for (const auto& row : rows) out_.width = std::max(out_.width, static_cast<int>(row.size()));
        if (out_.width == 0) return fail("it has no rows"), false;
        out_.corners.assign(static_cast<std::size_t>(out_.width) * static_cast<std::size_t>(out_.height), Blueprint::kKeep);
        out_.origin_x = out_.width / 2;
        out_.origin_y = out_.height / 2;
        if (json.contains("origin")) {
            out_.origin_x = json["origin"].at(0).get<int>();
            out_.origin_y = json["origin"].at(1).get<int>();
        }
        for (int y = 0; y < out_.height; ++y) {
            const auto& row = rows[static_cast<std::size_t>(y)];
            for (int x = 0; x < static_cast<int>(row.size()); ++x) {
                const auto it = legend_.find(row[static_cast<std::size_t>(x)]);
                if (it == legend_.end()) {
                    return fail("character '" + row[static_cast<std::size_t>(x)] + "' of row " + std::to_string(y) +
                                " is not in the legend"), false;
                }
                const Symbol& symbol = it->second;
                if (symbol.terrain) set_corner(x, y, *symbol.terrain);
                if (symbol.object) {
                    const bool solid = symbol.object->footprint_w > 0;
                    const float half = solid && symbol.object->footprint_w % 2 == 0 ? 0.0f : 0.5f;
                    add_object(*symbol.object, static_cast<float>(x) + half, static_cast<float>(y) + (solid ? 0.0f : 0.5f));
                }
                if (!symbol.mark.empty() &&
                    !add_mark(symbol.mark, static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f)) {
                    return false;
                }
            }
        }
        return true;
    }

    // What does not fit in a grid: exact places.
    bool read_lists(const nlohmann::json& json) {
        if (json.contains("objects")) {
            for (const auto& item : json["objects"]) {
                const auto* type = object_type(item.at("object").get<std::string>());
                if (!type) return false;
                add_object(*type, item.at("x").get<float>(), item.at("y").get<float>());
            }
        }
        if (json.contains("marks")) {
            for (const auto& [name, at] : json["marks"].items()) {
                if (!add_mark(name, at.at(0).get<float>(), at.at(1).get<float>())) return false;
            }
        }
        return true;
    }

    void set_corner(int x, int y, std::uint8_t terrain) {
        out_.corners[static_cast<std::size_t>(y) * static_cast<std::size_t>(out_.width) + static_cast<std::size_t>(x)] = terrain;
    }

    void add_object(const ObjectType& type, float x, float y) {
        out_.objects.push_back({type.kind, x, y});
        if (type.footprint_w > 0) bases_.emplace_back(&type, x, y);
    }

    bool add_mark(const std::string& name, float x, float y) {
        if (out_.marks.emplace(name, std::pair{x, y}).second) return true;
        return fail("mark \"" + name + "\" is repeated"), false;
    }

    // A x B tiles are blocked by their (A - 1) x (B - 1) inner corners, upwards
    // from the base.
    bool paint_footprint(const ObjectType& type, float x, float y) {
        const int left = static_cast<int>(std::lround(x - static_cast<float>(type.footprint_w) / 2.0f));
        const int bottom = static_cast<int>(std::lround(y));
        const int top = bottom - type.footprint_h;
        if (left < 0 || top < 0 || left + type.footprint_w >= out_.width || bottom >= out_.height) {
            return fail("the object at (" + std::to_string(x) + ", " + std::to_string(y) + ") does not fit"), false;
        }
        for (int cy = top + 1; cy < bottom; ++cy) {
            for (int cx = left + 1; cx < left + type.footprint_w; ++cx) set_corner(cx, cy, *foundation_);
        }
        return true;
    }

    const TerrainCatalog& terrain_;
    const ObjectTypes& objects_;
    std::string& error_;
    std::optional<std::uint8_t> foundation_;
    std::unordered_map<std::string, Symbol> legend_;
    std::vector<std::tuple<const ObjectType*, float, float>> bases_;
    Blueprint out_;
};

}  // namespace

bool load_object_types(const nlohmann::json& world_objects_json, ObjectTypes& out, std::string& error) {
    try {
        for (const auto& item : world_objects_json.at("objects")) {
            ObjectType type;
            type.kind = item.at("id").get<std::uint16_t>();
            if (item.contains("footprint")) {
                type.footprint_w = item["footprint"].at(0).get<int>();
                type.footprint_h = item["footprint"].at(1).get<int>();
                if (type.footprint_w < 2 || type.footprint_h < 2) {
                    error = "world_objects: a footprint needs at least 2 x 2 tiles";
                    return false;
                }
            }
            out[item.at("code").get<std::string>()] = type;
        }
    } catch (const nlohmann::json::exception& e) {
        error = std::string("world_objects: ") + e.what();
        return false;
    }
    return true;
}

std::optional<Blueprint> parse_blueprint(const nlohmann::json& json, const TerrainCatalog& terrain,
                                         const ObjectTypes& objects, std::string& error) {
    try {
        return Parser(terrain, objects, error).run(json);
    } catch (const nlohmann::json::exception& e) {
        error = json.is_object() ? json.value("name", std::string()) + ": " + e.what() : e.what();
        return std::nullopt;
    }
}

}  // namespace tf::worldgen
