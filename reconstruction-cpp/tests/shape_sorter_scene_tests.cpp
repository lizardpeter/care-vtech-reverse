#include <care/activities/ShapeSorter.hpp>
#include <care/rom/WordView.hpp>
#include <care/runtime/ClassDescriptor.hpp>
#include <care/runtime/ModeRegistry.hpp>
#include <care/runtime/ModeResources.hpp>
#include <care/runtime/ObjectRuntime.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void require(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}

const care::runtime::ClassDescriptor* find_class(
    const care::runtime::ClassCatalog& catalog, std::uint16_t descriptor
) {
    return catalog.find(descriptor);
}

void require_handler(const care::runtime::ClassCatalog& catalog,
                     std::uint16_t descriptor, std::uint16_t event,
                     std::uint32_t target) {
    const auto* cls = find_class(catalog, descriptor);
    require(cls != nullptr, "missing Shape Sorter class descriptor");
    const auto* handler = care::runtime::find_event_handler(*cls, event);
    require(handler && handler->target_word && *handler->target_word == target,
            "Shape Sorter event table target mismatch");
}
}

int main(int argc, char** argv) {
    using namespace care;
    using namespace care::runtime;
    using namespace care::activities;
    require(argc == 2, "expected assembled ROM path");
    std::ifstream input(argv[1], std::ios::binary);
    require(bool(input), "cannot open assembled ROM");
    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)), {});
    require(bytes.size() == 0x600000 || bytes.size() == 0x800000,
            "unexpected assembled ROM size");
    const rom::WordView rom_view(bytes);

    auto descriptors = scan_class_descriptors(rom_view);
    auto catalog = make_class_catalog(std::move(descriptors));
    const auto registry = parse_mode_registry(rom_view);
    const auto pointers = parse_mode_resource_pointer_table(rom_view);
    require(registry && pointers, "could not parse mode registry/resource pointers");
    std::vector<std::uint16_t> known;
    known.reserve(catalog.descriptors.size());
    for (const auto& cls : catalog.descriptors)
        known.push_back(static_cast<std::uint16_t>(cls.descriptor_word));

    constexpr std::array<ModeId, 4> modes{
        ModeId::ShapeSorterA, ModeId::ShapeSorterB,
        ModeId::ShapeSorterC, ModeId::ShapeSorterD,
    };
    constexpr std::array<std::uint16_t, 4> streamed{8, 9, 8, 8};
    constexpr std::array<std::uint16_t, 4> immediate{14, 13, 14, 14};
    constexpr std::array<std::uint16_t, 4> target_state{1, 0, 3, 2};
    for (std::size_t i = 0; i < modes.size(); ++i) {
        const auto mode = modes[i];
        const auto record_it = std::find_if(registry->records.begin(), registry->records.end(),
            [mode](const auto& record) { return record.mode == mode; });
        require(record_it != registry->records.end(), "missing Shape Sorter mode record");
        const auto spawns = parse_spawn_list(rom_view, record_it->primary_spawn_list_word);
        require(spawns.ok(), "invalid Shape Sorter top-level spawn list");
        const auto resources = parse_mode_resource_objects(
            rom_view, pointers->resource_block_words[static_cast<std::size_t>(mode)], known
        );
        require(resources.has_value(), "invalid Shape Sorter resource sections");
        const auto manifest = build_mode_object_manifest(catalog, spawns, *resources);
        require(manifest.has_value(), "could not build Shape Sorter object manifest");
        const auto scene = shape_sorter_scene_view(mode, *manifest);
        require(scene.has_value(), "Shape Sorter scene topology mismatch");
        require(scene->streamed_4443_count == streamed[i], "wrong 4443 streamed object count");
        require(scene->immediate_4643_count == immediate[i], "wrong 4643 immediate object count");
        require(scene->spawn.falling.size() == 4, "wrong falling-object count");
        require(scene->spawn.companion.object.constructor_target_word == 0x028D44,
                "wrong BE45 companion constructor");
        for (const auto& falling : scene->spawn.falling)
            require(falling.object.constructor_target_word == 0x027DE7,
                    "wrong BAB8 falling constructor");
        require(manifest->section_4643[scene->coordinator_index].config_state == 2,
                "wrong B8E1 coordinator config");
        require(manifest->section_4643[scene->target_index].config_state == target_state[i],
                "wrong B97E variant config");
    }

    const auto* coordinator = find_class(catalog, ShapeSorterCoordinatorDescriptorWord);
    const auto* falling = find_class(catalog, ShapeSorterFallingDescriptorWord);
    require(coordinator && coordinator->instance_words == 0x23
            && coordinator->constructor_target_word == 0x02311C
            && coordinator->destructor_target_word == 0x023214,
            "B8E1 constructor/destructor ABI mismatch");
    require_handler(catalog, ShapeSorterCoordinatorDescriptorWord, 0x0001, 0x0232CA);
    require_handler(catalog, ShapeSorterCoordinatorDescriptorWord, 0x0101, 0x023207);
    require_handler(catalog, ShapeSorterCoordinatorDescriptorWord, 0x2010, 0x0232BD);
    require_handler(catalog, ShapeSorterCoordinatorDescriptorWord, 0x2014, 0x023238);
    require_handler(catalog, ShapeSorterCoordinatorDescriptorWord, 0x2015, 0x023241);
    require_handler(catalog, ShapeSorterCoordinatorDescriptorWord, 0x201A, 0x0231CF);
    require(falling && falling->instance_words == 8
            && falling->constructor_target_word == 0x027DE7
            && falling->destructor_target_word == 0x027E29,
            "BAB8 constructor/destructor ABI mismatch");
    require_handler(catalog, ShapeSorterFallingDescriptorWord, 0x0103, 0x027E98);
    require_handler(catalog, ShapeSorterFallingDescriptorWord, 0x2014, 0x027E63);
    require_handler(catalog, ShapeSorterFallingDescriptorWord, 0x2015, 0x027E6C);
    require_handler(catalog, ShapeSorterFallingDescriptorWord, 0x201E, 0x027F77);
    require_handler(catalog, ShapeSorterTargetDescriptorWord, 0x2004, 0x022673);
    require_handler(catalog, ShapeSorterInputDescriptorWord, 0x2105, 0x0208EB);

    return 0;
}
