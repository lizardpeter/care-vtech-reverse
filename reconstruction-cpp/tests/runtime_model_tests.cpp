#include <array>
// Runtime regression checks must execute in Release builds too.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>

#include <care/activities/ActivityState.hpp>
#include <care/activities/ColorChampion.hpp>
#include <care/activities/FriendMatching.hpp>
#include <care/activities/Tenderheart.hpp>
#include <care/activities/NumberMatching.hpp>
#include <care/activities/FunshineBear.hpp>
#include <care/activities/BedtimeBear.hpp>
#include <care/activities/AlphabetAdventure.hpp>
#include <care/activities/ColorChampionObjects.hpp>
#include <care/activities/ShapeSorter.hpp>
#include <care/activities/ShareBear.hpp>
#include <care/audio/AudioIds.hpp>
#include <care/audio/AudioSlotRuntime.hpp>
#include <care/audio/HiddenAudioSequence.hpp>
#include <care/audio/AudioImageLayout.hpp>
#include <care/audio/ImaAdpcm.hpp>
#include <care/audio/InstrumentBank.hpp>
#include <care/audio/InstrumentTable.hpp>
#include <care/audio/SunplusVoiceObject.hpp>
#include <care/audio/SunplusInstrumentObject.hpp>
#include <care/audio/SunMidi.hpp>
#include <care/audio/SunMidiCorpus.hpp>
#include <care/audio/RetailSequenceLayout.hpp>
#include <care/audio/VoiceSfxBank.hpp>

#include <care/runtime/ActivationState.hpp>
#include <care/runtime/ActivityRules.hpp>
#include <care/runtime/ClassDescriptor.hpp>
#include <care/runtime/ClassCorpus.hpp>
#include <care/runtime/ClassId.hpp>
#include <care/runtime/ActivitySelection.hpp>
#include <care/runtime/EventCorpus.hpp>
#include <care/runtime/EventDispatcher.hpp>
#include <care/runtime/EventId.hpp>
#include <care/runtime/FeedbackController.hpp>
#include <care/runtime/GameplayFlow.hpp>
#include <care/runtime/HiddenAudioTest.hpp>
#include <care/runtime/HiddenAudioController.hpp>
#include <care/runtime/Input.hpp>
#include <care/runtime/LearningAdventureSelector.hpp>
#include <care/runtime/LearningZoneSelector.hpp>
#include <care/runtime/LearningZoneRating.hpp>
#include <care/runtime/ModeAudioPolicy.hpp>
#include <care/runtime/ModeId.hpp>
#include <care/runtime/ModeLifecycle.hpp>
#include <care/runtime/ModeLoading.hpp>
#include <care/runtime/ModeObjectLifecycle.hpp>
#include <care/runtime/ModeRegistry.hpp>
#include <care/runtime/ModeResources.hpp>
#include <care/runtime/ModeRuntimePlan.hpp>
#include <care/runtime/ObjectRuntime.hpp>
#include <care/runtime/RootRuntime.hpp>
#include <care/runtime/TargetedResourceCommand.hpp>
#include <care/runtime/RetailGlobals.hpp>
#include <care/runtime/RuntimeTransitionPlan.hpp>
#include <care/runtime/RuntimeObjectSet.hpp>
#include <care/runtime/MenuConfig.hpp>
#include <care/runtime/MenuController.hpp>
#include <care/runtime/ModeTransition.hpp>
#include <care/runtime/PersistentState.hpp>
#include <care/rom/WordView.hpp>
#include <care/platform/StartupResourceVm.hpp>
#include <care/platform/StartupResourceVmDecoder.hpp>
#include <care/graphics/GraphicsHardware.hpp>
#include <care/graphics/FrameRenderer.hpp>
#include <care/graphics/GraphicsLifecycle.hpp>
#include <care/graphics/IndexedRenderer.hpp>
#include <care/graphics/PackedPixels.hpp>
#include <care/graphics/PageRenderer.hpp>
#include <care/graphics/PageScanlineRenderer.hpp>
#include <care/graphics/Rgb555.hpp>
#include <care/graphics/SceneAttributes.hpp>
#include <care/graphics/SceneAddressManifest.hpp>
#include <care/graphics/ScanlineComposer.hpp>
#include <care/graphics/SceneScanlineRenderer.hpp>
#include <care/graphics/Spg2xxPpu.hpp>
#include <care/graphics/SpgRendererSemantics.hpp>
#include <care/graphics/SpriteScanlineRenderer.hpp>

using namespace care::runtime;
using namespace care::activities;
using namespace care::audio;
using namespace care::platform;

static_assert(StartupResourceVmWrapperWord == 0x15980);
static_assert(StartupResourceVmWord == 0x159B3);
static_assert(StartupFirmwareSignatureCheckWord == 0x157CC);
static_assert(FarWordReadServiceWord == 0x1A60E);
static_assert(GlobalTickReadServiceWord == 0x26E62);
static_assert(GlobalTickWord == 0x1F11);
static_assert(StartupVmEndWord == 0xFFFF);
static_assert(static_cast<std::uint16_t>(StartupVmOpcode::LoadPalette) == 0x0001);
static_assert(static_cast<std::uint16_t>(StartupVmOpcode::FillPalette) == 0x000E);
static_assert(startup_vm_page_action(0xFFFF) == StartupVmPageAction::Disable);
static_assert(startup_vm_page_action(0x0000) == StartupVmPageAction::Configure);
static_assert(StartupVmFarJump{0x1234, 0x0002}.word0 == 0x1234);
static_assert(StartupVmFarJump{0x1234, 0x0002}.word1 == 0x0002);
static_assert(Page1SetupServiceWord == 0x1A07A);
static_assert(Page2SetupServiceWord == 0x1A266);
static_assert(PaletteFillServiceWord == 0x1A6B0);

static_assert(static_cast<std::uint16_t>(care::graphics::PpuRegister::Page1Attributes) == 0x2812);
static_assert(static_cast<std::uint16_t>(care::graphics::PpuRegister::Page2Control) == 0x2819);
static_assert(static_cast<std::uint16_t>(care::graphics::PpuRegister::SpriteDmaStatusLength) == 0x2872);
static_assert(care::graphics::page_bits_per_pixel(0x0000) == 2);
static_assert(care::graphics::page_bits_per_pixel(0x0001) == 4);
static_assert(care::graphics::page_bits_per_pixel(0x0002) == 6);
static_assert(care::graphics::page_bits_per_pixel(0x0003) == 8);
static_assert(care::graphics::tile_width_pixels(0x0000) == 8);
static_assert(care::graphics::tile_width_pixels(0x0010) == 16);
static_assert(care::graphics::tile_width_pixels(0x0020) == 32);
static_assert(care::graphics::tile_width_pixels(0x0030) == 64);
static_assert(care::graphics::tile_height_pixels(0x0000) == 8);
static_assert(care::graphics::tile_height_pixels(0x0040) == 16);
static_assert(care::graphics::tile_height_pixels(0x0080) == 32);
static_assert(care::graphics::tile_height_pixels(0x00C0) == 64);
static_assert(care::graphics::flip_x(0x0004));
static_assert(care::graphics::flip_y(0x0008));
static_assert(care::graphics::page_bitmap_mode(0x0001));
static_assert(care::graphics::page_row_scroll(0x0010));
static_assert(care::graphics::page_vertical_compression(0x0040));
static_assert(care::graphics::page_blending(0x0100));
static_assert(care::graphics::sprite_blending(0x4000));
static_assert(care::graphics::palette_base_index(0x0F00) == 240);
static_assert(care::graphics::palette_base_index(0x0F01) == 240);
static_assert(care::graphics::palette_base_index(0x0F02) == 192);
static_assert(care::graphics::palette_base_index(0x0F03) == 0);

static_assert(care::graphics::expand_5_to_8(0) == 0);
static_assert(care::graphics::expand_5_to_8(31) == 255);
static_assert(care::graphics::decode_spg_palette_word(0x7C00)
    == care::graphics::SpgPaletteColor{
        .rgb = {255, 0, 0},
        .transparent = false,
    });
static_assert(care::graphics::decode_spg_palette_word(0x03E0)
    == care::graphics::SpgPaletteColor{
        .rgb = {0, 255, 0},
        .transparent = false,
    });
static_assert(care::graphics::decode_spg_palette_word(0x001F)
    == care::graphics::SpgPaletteColor{
        .rgb = {0, 0, 255},
        .transparent = false,
    });
static_assert(care::graphics::spg_palette_rgb888(0x7FFF) == 0x00FFFFFF);
static_assert(care::graphics::decode_spg_palette_word(0x8000).transparent);
static_assert(care::graphics::spg_palette_rgb888(0xFC00) == 0x00FF0000);
static_assert(care::graphics::spg_blend_weight(0) == 0x08);
static_assert(care::graphics::spg_blend_weight(1) == 0x10);
static_assert(care::graphics::spg_blend_weight(2) == 0x18);
static_assert(care::graphics::spg_blend_weight(3) == 0x20);
static_assert(care::graphics::spg_blend_weight(7) == 0x20);
static_assert(care::graphics::mix_spg_5bit_channel(0, 31, 0x10) == 15);
static_assert(care::graphics::spg_composite_rgb555(
    0x001F, 0x7C00, false, 0
) == 0x7C00);
static_assert(care::graphics::spg_composite_rgb555(
    0x001F, 0xFC00, true, 0
) == 0x001F);
static_assert(care::graphics::spg_composite_rgb555(
    0x8000, 0x7C00, true, 0
) == 0x7C00);
static_assert(care::graphics::spg_composite_rgb555(
    0x001F, 0x7C00, true, 3
) == 0x7C00);
static_assert(care::graphics::spg_palette_index(0x0F00, 3) == 243);
static_assert(care::graphics::spg_palette_index(0x0F01, 15) == 255);
static_assert(care::graphics::spg_palette_index(0x0F02, 63) == 255);
static_assert(care::graphics::spg_palette_index(0x0F03, 255) == 255);
static_assert(care::graphics::spg_words_per_tile(0x0000) == 8);
static_assert(care::graphics::spg_words_per_tile(0x0033) == 256);
static_assert(care::graphics::spg_extended_attribute_byte(0xABCD, false) == 0xCD);
static_assert(care::graphics::spg_extended_attribute_byte(0xABCD, true) == 0xAB);

constexpr auto extended_tile = care::graphics::apply_spg_extended_attribute(
    0x0001,
    0x0008,
    0x6A
);
static_assert((extended_tile.attributes & care::graphics::PaletteSelectMask) == 0x0A00);
static_assert(!care::graphics::flip_x(extended_tile.attributes));
static_assert(care::graphics::flip_y(extended_tile.attributes));
static_assert(care::graphics::page_blending(extended_tile.control));

constexpr auto global_tile = care::graphics::apply_spg_extended_attribute(
    0x0F0D,
    care::graphics::PageUseGlobalAttributesMask | 0x0008,
    0x00
);
static_assert(global_tile.attributes == 0x0F0D);
static_assert(global_tile.control
    == (care::graphics::PageUseGlobalAttributesMask | 0x0008));

constexpr care::graphics::SpgSpriteEntry centered_sprite{
    .tile = 1,
    .raw_x = 0,
    .raw_y = 0,
    .attributes = 0x0000,
};
static_assert(centered_sprite.visible());
static_assert(centered_sprite.width() == 8);
static_assert(centered_sprite.height() == 8);
static_assert(care::graphics::spg_sprite_position(centered_sprite, 0)
    == care::graphics::SpgSpritePosition{156, 124});
static_assert(care::graphics::spg_sprite_position(
    care::graphics::SpgSpriteEntry{
        .tile = 1,
        .raw_x = 10,
        .raw_y = 20,
        .attributes = 0x0000,
    },
    care::graphics::SpriteDirectCoordinateMask
) == care::graphics::SpgSpritePosition{10, 20});

constexpr auto page_lookup = care::graphics::spg_page_tile_lookup(
    10,
    0,
    12,
    3,
    0x0000,
    0x0008
);
static_assert(page_lookup.bitmap_y == 13);
static_assert(page_lookup.tile_row == 1);
static_assert(page_lookup.tile_scanline == 5);
static_assert(page_lookup.effective_x_scroll == 12);
static_assert(page_lookup.tile_column == 1);
static_assert(page_lookup.tile_address == 65);
static_assert(page_lookup.tilemap_word_offset == 65);
static_assert(page_lookup.attribute_word_offset == 32);
static_assert(page_lookup.attribute_high_byte);
static_assert(page_lookup.draw_x == -4);

constexpr auto row_scrolled_lookup = care::graphics::spg_page_tile_lookup(
    0,
    0,
    2,
    0,
    0x0000,
    care::graphics::PageRowScrollMask | care::graphics::PageEnableMask,
    -5
);
static_assert(row_scrolled_lookup.effective_x_scroll == -3);
static_assert(row_scrolled_lookup.tile_column == 63);
static_assert(row_scrolled_lookup.draw_x == -5);

constexpr auto wallpaper_lookup = care::graphics::spg_page_tile_lookup(
    0,
    4,
    0,
    0,
    0x0000,
    care::graphics::PageWallpaperMask | care::graphics::PageEnableMask
);
static_assert(wallpaper_lookup.tilemap_word_offset == 0);
static_assert(wallpaper_lookup.attribute_word_offset == 0);

static_assert(care::graphics::spg_tile_row_words(0x0001) == 2);
constexpr auto tile_address = care::graphics::spg_tile_graphics_address(
    3,
    5,
    2,
    0x0001,
    false
);
static_assert(tile_address.word_address == 0x0114);
static_assert(tile_address.byte_offset == 0x0228);
static_assert(tile_address.row_words == 2);
static_assert(tile_address.words_per_tile == 16);
static_assert(tile_address.source_row == 2);

constexpr auto flipped_tile_address = care::graphics::spg_tile_graphics_address(
    3,
    5,
    2,
    0x0001,
    true
);
static_assert(flipped_tile_address.word_address == 0x011A);
static_assert(flipped_tile_address.byte_offset == 0x0234);
static_assert(flipped_tile_address.source_row == 5);

constexpr auto scanline_order = care::graphics::spg_scanline_render_order();
static_assert(scanline_order.front()
    == care::graphics::SpgRenderStep{0, care::graphics::SpgRenderLayer::Page1});
static_assert(scanline_order[1]
    == care::graphics::SpgRenderStep{0, care::graphics::SpgRenderLayer::Page2});
static_assert(scanline_order[2]
    == care::graphics::SpgRenderStep{0, care::graphics::SpgRenderLayer::Sprites});
static_assert(scanline_order.back()
    == care::graphics::SpgRenderStep{3, care::graphics::SpgRenderLayer::Sprites});
static_assert(care::graphics::new_spg_line_buffer().front()
    == care::graphics::SpgTransparentPixel);
static_assert(care::graphics::new_spg_line_buffer().back()
    == care::graphics::SpgTransparentPixel);
static_assert(care::graphics::spg_tile_row_index(0, 8, false) == 0);
static_assert(care::graphics::spg_tile_row_index(0, 8, true) == 7);
static_assert(care::graphics::spg_tile_row_index(3, 8, true) == 4);
static_assert(care::graphics::page_enabled(0x0008));
static_assert(!care::graphics::page_enabled(0x0000));
static_assert(care::graphics::sprites_enabled(0x0001));
static_assert(care::graphics::page_priority(0x3000) == 3);
static_assert(care::graphics::with_page_priority(0x8ABC, 2) == 0xAABC);
static_assert(care::graphics::graphics_segment_word_base(3) == 0x00C0);
static_assert(care::graphics::packed_tile_bytes(8, 8, 4) == 32);
static_assert(care::graphics::full_palette_upload(0x12345).source_word == 0x12345);
static_assert(care::graphics::full_palette_upload(0x12345).destination_word == 0x2B00);
static_assert(care::graphics::full_palette_upload(0x12345).count_words == 256);
static_assert(care::graphics::palette_bank_upload(0x10000, 3).source_word == 0x10030);
static_assert(care::graphics::palette_bank_upload(0x10000, 3).destination_word == 0x2B30);
static_assert(care::graphics::palette_bank_upload(0x10000, 3).count_words == 16);
static_assert(care::graphics::clear_scroll_ram().destination_word == 0x2900);
static_assert(care::graphics::clear_scroll_ram().count_words == 256);
static_assert(care::graphics::initial_page_control(care::graphics::PageId::Page1) == 0x0002);
static_assert(care::graphics::initial_page_control(care::graphics::PageId::Page2) == 0x0006);
static_assert(care::graphics::enable_page(0x0002) == 0x000A);
static_assert(care::graphics::disable_page(0x000A) == 0x0002);
static_assert(care::graphics::video_shutdown_state().sprite_control == 0);
static_assert(care::graphics::video_shutdown_state().page1_control == 0);
static_assert(care::graphics::video_shutdown_state().page2_control == 0);
static_assert(care::graphics::PaletteTransparencyBit == 0x8000);
static_assert(care::graphics::palette_set_transparency_bit(0x1234) == 0x9234);
static_assert(care::graphics::disable_and_ack_video_irqs(0xFFFF).irq_enable == 0xFFF8);
static_assert(care::graphics::disable_and_ack_video_irqs(0xFFFF).status_ack == 0x0007);
static_assert(care::graphics::GraphicsDataSegmentValue == 0x003F);
static_assert(care::graphics::PaletteDescriptorOffsetGlobal == 0x0015);
static_assert(care::graphics::PaletteDescriptorSegmentGlobal == 0x0016);
static_assert(care::graphics::SystemInterfacePaletteOffset == 0xFFC2);
static_assert(care::graphics::SystemInterfacePaletteSegment == 0xFFC3);
static_assert(care::graphics::SystemInterfaceGraphicsSegment == 0xFFC4);

constexpr care::graphics::SystemGraphicsRoots graphics_roots{
    .palette_table_offset = 0x1234,
    .palette_table_segment = 0x0002,
    .graphics_segment = 0x0040,
};
static_assert(graphics_roots.palette_descriptor_table_word() == 0x21234);
static_assert(graphics_roots.graphics_word_base() == 0x1000);
static_assert(graphics_roots.shared_segments().page1_segment == 0x0040);
static_assert(care::graphics::palette_descriptor_slot(graphics_roots, 3).descriptor_word
    == 0x2123A);

constexpr auto tile_span = care::graphics::tile_graphics_span(
    0x0040,
    2,
    0x0001
);
static_assert(tile_span.words_per_tile == 16);
static_assert(tile_span.first_word == 0x1020);
static_assert(tile_span.end_word_exclusive == 0x1030);
static_assert(tile_span.first_byte == 0x2040);
static_assert(tile_span.end_byte_exclusive == 0x2060);

constexpr auto scene_manifest =
    care::graphics::scene_address_manifest(graphics_roots, 5);
static_assert(scene_manifest.palette.descriptor_word == 0x2123E);
static_assert(scene_manifest.segments.sprite_segment == 0x0040);
static_assert(care::graphics::shared_graphics_segments(0x1234).page1_segment == 0x1234);
static_assert(care::graphics::shared_graphics_segments(0x1234).page2_segment == 0x1234);
static_assert(care::graphics::shared_graphics_segments(0x1234).sprite_segment == 0x1234);

static_assert(RetailSequenceRanges.front().high_start == 0x06F230);
static_assert(RetailSequenceRanges.back().high_end == 0x07C698);
static_assert(retail_sequence_ranges_contiguous());
static_assert(retail_sequence_total_bytes() == 0xD468);
static_assert(RetailSequenceRanges[7].size_bytes() == 8190);

static_assert(SunMidiRetailNoteCount == 7'979);
static_assert(SunMidiRetailDurationCount == 3'053);
static_assert(SunMidiRetailProgramChangeCount == 144);
static_assert(SunMidiRetailTempoCount == 27);
static_assert(SunMidiRetailEndCount == 27);
static_assert(SunMidiRetailPitchOrExtendedCount == 0);
static_assert(SunMidiRetailUnknownWordCount == 0);
static_assert(SunMidiFamily8Notes + SunMidiFamily9Notes == SunMidiRetailNoteCount);
static_assert(SunMidiObservedChannels[6] == 9);
static_assert(SunMidiProgramMin == 0 && SunMidiProgramMax == 13);

static_assert(AudioSlotServiceWord == 0x0F330);
static_assert(ForcedAudioSlotReleaseWord == 0x0F525);
static_assert(AudioSlotMetadataTable0 == 0x065E);
static_assert(AudioSlotMetadataTable1 == 0x065F);
static_assert(AudioSlotMetadataTable2 == 0x0660);
static_assert(AudioSlotClearedSentinel == 0xFFFF);
static_assert(known_audio_playback_backend(0x8000) == AudioPlaybackBackend::Sequence);
static_assert(known_audio_playback_backend(0x801A) == AudioPlaybackBackend::Sequence);
static_assert(known_audio_playback_backend(0x2000) == AudioPlaybackBackend::Effect);
static_assert(known_audio_playback_backend(0xC01F) == AudioPlaybackBackend::Effect);
static_assert(!known_audio_playback_backend(0x1000).has_value());
static_assert(!known_audio_playback_backend(0x9000).has_value());
static_assert(known_audio_playback_service(0x8005) == 0x1C7D1);
static_assert(known_audio_playback_service(0x2001) == 0x258EA);
static_assert(!known_audio_playback_service(0x3000).has_value());
static_assert(AudioSlotReleaseEvent == EventId::AudioSlotReleased);

constexpr bool audio_slot_runtime_flow() {
    AudioSlotRuntime runtime{};
    runtime.slots[0].field_065e = 1;
    runtime.slots[0].field_065f = 2;
    runtime.slots[0].field_0660 = 3;
    if (runtime.slots[0].cleared()) {
        return false;
    }
    if (!runtime.clear_metadata_after_forced_release(0)
        || !runtime.slots[0].cleared()) {
        return false;
    }
    return !runtime.clear_metadata_after_forced_release(RuntimeAudioSlotCount);
}
static_assert(audio_slot_runtime_flow());

static_assert(SequenceCount == 27);
static_assert(VoiceSfxCount == 298);
static_assert(SequenceVoicePointerCount == 325);
static_assert(InstrumentTableLowByteStart == 0x101832);
static_assert(InstrumentTableLowByteEnd == 0x1018EE);
static_assert(InstrumentFarSegmentMin == 0x0020);
static_assert(InstrumentFarSegmentMax == 0x002F);
static_assert(high_offset_from_word_address(0x200000) == 0);
static_assert(high_offset_from_word_address(0x200123) == 0x246);

static_assert(InstrumentObjectCount == 35);
static_assert(RuntimeAudioSlotCount == 100);
static_assert(VoiceSampleRateHz == 11'025);
static_assert(sequence_test_id(0) == 0x8000);
static_assert(sequence_test_id(26) == 0x801A);
static_assert(!sequence_test_id(27).has_value());
static_assert(sequence_index_from_test_id(0x8000) == 0);
static_assert(sequence_index_from_test_id(0x801A) == 26);
static_assert(voice_sfx_pointer_table_index(0) == 27);
static_assert(voice_sfx_pointer_table_index(297) == 324);
static_assert(!voice_sfx_pointer_table_index(298).has_value());

static_assert(RetailClassDescriptorCount == 95);
static_assert(RetailDirectObjectCreateCalls == 81);
static_assert(RetailRecoveredConstantCreateCalls == 74);
static_assert(RetailDistinctDirectlyInstantiatedClasses == 36);
static_assert(RetailDistinctClassMethodEntrypoints == 645);
static_assert(RetailPreUnloadReceiverClasses == 79);
static_assert(RetailUpdateTickReceiverClasses == 27);

static_assert(LateBootstrapWord == 0x2B9A5);
static_assert(StartupRoutineWord == 0x2405D);
static_assert(RuntimeEntryWord == 0x240CA);
static_assert(RootRuntimeInstanceWords == 10);
static_assert(RootRuntimeConstructorWord == 0x24D27);
static_assert(RootRuntimeDestructorWord == 0x24D54);
static_assert(root_runtime_handler(EventId::RequestModeTransition) == 0x24D59);
static_assert(root_runtime_handler(EventId::ModeObjectsUnloaded) == 0x24DC9);
static_assert(root_runtime_handler(EventId::UpdateTick) == 0x24DE6);
static_assert(root_runtime_handler(EventId::ModeResourcesLoaded) == 0x25005);

constexpr bool root_runtime_transition_flow() {
    RootRuntimeState root{};
    if (!root_transition_sequence_valid(root)) {
        return false;
    }

    root.request_transition({ModeId::FriendMatching, 0x0804});
    if (root.phase != RootTransitionPhase::ReleaseRequested
        || !root_transition_sequence_valid(root)) {
        return false;
    }

    root.mode_objects_unloaded();
    if (root.phase != RootTransitionPhase::OldObjectsDestroyed) {
        return false;
    }

    root.begin_loading_pending_mode();
    if (root.phase != RootTransitionPhase::LoadingNewMode) {
        return false;
    }

    root.mode_resources_loaded();
    if (root.phase != RootTransitionPhase::ResourcesReady) {
        return false;
    }

    root.mode_enter_broadcast_complete();
    if (root.phase != RootTransitionPhase::Entered
        || root.current_mode != ModeId::FriendMatching
        || root.transition_pending()) {
        return false;
    }

    root.settle();
    return root.phase == RootTransitionPhase::Idle
        && root.current_mode == ModeId::FriendMatching
        && root_transition_sequence_valid(root);
}

static_assert(root_runtime_transition_flow());

static_assert(ResourceModeIndexGlobal == 0x2052);
static_assert(SavedCurrentActivityModeGlobal == 0x21FA);
static_assert(PersistentSettingsProgressGlobal == 0x21FD);
static_assert(CurrentRuntimeModeGlobal == 0x21FE);

constexpr bool retail_global_mode_flow() {
    RetailRuntimeGlobals globals{};
    globals.select_mode(ModeId::ColorChampion);
    if (globals.current_mode != ModeId::ColorChampion
        || globals.resource_mode_index != 0x13) {
        return false;
    }
    globals.remember_current_activity();
    return globals.saved_current_activity_mode == ModeId::ColorChampion;
}
static_assert(retail_global_mode_flow());

static_assert(to_underlying(ClassId::RootRuntime) == 0xBB62);
static_assert(to_underlying(ClassId::MenuNavigationController) == 0xB4D4);
static_assert(to_underlying(ClassId::LearningAdventureSelector) == 0xB448);
static_assert(to_underlying(ClassId::SharedFeedbackController) == 0xB99C);
static_assert(to_underlying(ClassId::HiddenAudioTestController) == 0xB6E1);
static_assert(to_underlying(ClassId::ShapeSorterFallingObject) == 0xBAB8);
static_assert(to_underlying(ClassId::ColorChampionResourceObject) == 0xB3A8);

static_assert(ControllerDecodeServiceWord == 0x24A1C);
static_assert(OkEventLoadWord == 0x24B10);
static_assert(QuitEventLoadWord == 0x24B14);
static_assert(HelpEventLoadWord == 0x24B18);
static_assert(AbcEventLoadWord == 0x24B1C);
static_assert(DirectionalEventLoadWord == 0x24B63);
static_assert(InputReleaseEventLoadWord == 0x24AA4);
static_assert(HiddenGestureEventLoadWord == 0x24A80);
static_assert(controller_button_event(1) == EventId::OkConfirm);
static_assert(controller_button_event(2) == EventId::QuitBack);
static_assert(controller_button_event(3) == EventId::Help);
static_assert(controller_button_event(4) == EventId::AbcLearningZone);
static_assert(!controller_button_event(0).has_value());
static_assert(!controller_button_event(5).has_value());

static_assert(TargetedResourceCommandEvent2034 == 0x2034);
static_assert(Generic2034ReceiverWord == 0x26C78);
static_assert(TargetedCommandRelatedServices.size() == 5);
static_assert(TargetedCommandRelatedServices[1] == 0x0EF45);
static_assert(Generic2034ReceiverConstructorWord == 0x26AD5);
static_assert(Unmatched2034TargetKey == 0xFFFF);
static_assert(bb92_target_key_for_resource_type(0x045D) == 0);
static_assert(bb92_target_key_for_resource_type(0x045E) == 1);
static_assert(bb92_target_key_for_resource_type(0x0460) == 2);
static_assert(bb92_target_key_for_resource_type(0x0461) == 3);
static_assert(bb92_target_key_for_resource_type(0x8000) == 4);
static_assert(bb92_target_key_for_resource_type(0x8001) == 5);
static_assert(bb92_target_key_for_resource_type(0x045F) == 6);
static_assert(bb92_target_key_for_resource_type(0x1234) == 0xFFFF);
static_assert(is_observed_menu_2034_target_key(4));
static_assert(is_observed_menu_2034_target_key(5));
static_assert(is_observed_menu_2034_target_key(6));
static_assert(!is_observed_menu_2034_target_key(3));
static_assert(TargetedResourceCommand2034{0x0431}.targets(0x0431));
static_assert(!TargetedResourceCommand2034{0x0431}.targets(0x0432));
static_assert(Generic2034ResourceHandleOffset == 0x0002);
static_assert(Generic2034ReceiverKeyOffset == 0x0003);
static_assert(Generic2034ConfiguredCueOffset == 0x0004);
static_assert(Generic2034CueActiveOffset == 0x0005);
static_assert(Generic2034VisualUpdateServiceWord == 0x0EEBE);
static_assert(Generic2034ObjectStateServiceWord == 0x0EF45);
static_assert(Generic2034ResourceCommitServiceWord == 0x0DFF9);
static_assert(Generic2034CueStartServiceWord == 0x0F23F);
static_assert(Generic2034CueStopServiceWord == 0x0F525);
static_assert(targeted_resource_command_path(0)
    == TargetedResourceCommandPath::CueStopOrStart);
static_assert(targeted_resource_command_path(3)
    == TargetedResourceCommandPath::CueStopOrStart);
static_assert(targeted_resource_command_path(4)
    == TargetedResourceCommandPath::ResourceVisualUpdate);
static_assert(targeted_resource_command_path(5)
    == TargetedResourceCommandPath::ResourceVisualUpdate);
static_assert(targeted_resource_command_path(6)
    == TargetedResourceCommandPath::ResourceReset);
static_assert(targeted_resource_command_path(7)
    == TargetedResourceCommandPath::Unmatched);
static_assert(TargetedResourceCommand2034{0, 0, 0, 0}
    .stops_without_restart());
static_assert(TargetedResourceCommand2034{2, 0, 1, 0}
    .starts_cue_after_stop());
static_assert(!TargetedResourceCommand2034{4, 0, 1, 2}
    .starts_cue_after_stop());
static_assert(TargetedResourceCommand2034{4, 0, 1, 2}.action_pair_nonzero());

constexpr bool activation_state_flow() {
    ActivationState state{};
    if (state.active()) {
        return false;
    }
    state.apply(EventId::Activate);
    if (!state.active() || state.active_word != 1) {
        return false;
    }
    state.apply(EventId::Deactivate);
    return !state.active() && state.active_word == 0;
}
static_assert(activation_state_flow());

static_assert(event_receiver_count(0x0101) == 79);
static_assert(event_receiver_count(0x0103) == 69);
static_assert(event_receiver_count(0x2014) == 40);
static_assert(event_receiver_count(0x2015) == 40);
static_assert(event_receiver_count(0x201A) == 33);
static_assert(event_receiver_count(0x2034) == 21);
static_assert(event_receiver_count(0x2004) == 16);
static_assert(event_receiver_count(0x9999) == 0);
static_assert(AudioSlotReleasedUniqueHandlers == 64);
static_assert(AudioSlotReleasedHandlersCallingSlotService == 62);

static_assert(to_underlying(EventId::OkConfirm) == 0x2101);
static_assert(to_underlying(EventId::HiddenTestGesture) == 0x2108);
static_assert(to_underlying(EventId::RequestModeTransition) == 0x2003);
static_assert(to_underlying(EventId::ModeResourcesLoaded) == 0x0100);
static_assert(to_underlying(EventId::PreUnloadRelease) == 0x0101);
static_assert(to_underlying(EventId::ModeObjectsUnloaded) == 0x0102);
static_assert(to_underlying(EventId::ModeEnter) == 0x201A);
static_assert(ModeTransitionLifecycleEvents[0] == EventId::RequestModeTransition);
static_assert(ModeTransitionLifecycleEvents[1] == EventId::PreUnloadRelease);
static_assert(ModeTransitionLifecycleEvents[2] == EventId::ModeObjectsUnloaded);
static_assert(ModeTransitionLifecycleEvents[3] == EventId::ModeResourcesLoaded);
static_assert(ModeTransitionLifecycleEvents[4] == EventId::ModeEnter);
static_assert(to_underlying(ModeId::FunshineCompletionInterstitial) == 0x01);
static_assert(to_underlying(ModeId::FriendCompletionInterstitial) == 0x02);
static_assert(to_underlying(ModeId::ShareCompletionInterstitial) == 0x03);
static_assert(to_underlying(ModeId::TenderheartCompletionInterstitial) == 0x04);
static_assert(to_underlying(ModeId::FunshineInternal07) == 0x07);
static_assert(to_underlying(ModeId::FunshineInternal09) == 0x09);
static_assert(to_underlying(ModeId::MainMenu) == 0x1D);
static_assert(to_underlying(ModeId::HiddenAudioTest) == 0x25);

static_assert(DifficultyMenuConfirmHandlerWord == 0x18A89);
static_assert(PlayerCountMenuConfirmHandlerWord == 0x18ADF);
static_assert(MusicMenuConfirmHandlerWord == 0x18AF9);
static_assert(bit_backed_menu_initial_state(
    BitBackedMenuSetting::Difficulty,
    PersistentState{}
).selected_index == 0);
static_assert(bit_backed_menu_initial_state(
    BitBackedMenuSetting::Difficulty,
    PersistentState{PersistentState::DifficultyMask}
).selected_index == 1);
static_assert(bit_backed_menu_initial_state(
    BitBackedMenuSetting::PlayerCount,
    PersistentState{}
).selected_index == 0);
static_assert(bit_backed_menu_initial_state(
    BitBackedMenuSetting::PlayerCount,
    PersistentState{PersistentState::TwoPlayerMask}
).selected_index == 1);

constexpr bool bit_backed_menu_apply_flow() {
    PersistentState state{};
    apply_bit_backed_menu_selection(
        state,
        {BitBackedMenuSetting::Difficulty, 1}
    );
    if (!state.difficult()) {
        return false;
    }
    apply_bit_backed_menu_selection(
        state,
        {BitBackedMenuSetting::PlayerCount, 1}
    );
    if (!state.two_player()) {
        return false;
    }
    apply_bit_backed_menu_selection(
        state,
        {BitBackedMenuSetting::Difficulty, 0}
    );
    return !state.difficult() && state.two_player();
}
static_assert(bit_backed_menu_apply_flow());

static_assert(menu_direction_masks(0x0001).decrement == DirectionMask::Up);
static_assert(menu_direction_masks(0x0001).increment == DirectionMask::Down);
static_assert(menu_direction_masks(0x0000).decrement == DirectionMask::Left);
static_assert(menu_direction_masks(0x0000).increment == DirectionMask::Right);

static_assert(to_underlying(DirectionMask::Left) == 0x0001);
static_assert(to_underlying(DirectionMask::Right) == 0x0002);
static_assert(to_underlying(DirectionMask::Up) == 0x0010);
static_assert(to_underlying(DirectionMask::Down) == 0x0020);
static_assert(has_direction(0x0020, DirectionMask::Down));
static_assert(!has_direction(0x0020, DirectionMask::Up));

static_assert(HiddenAudioControllerConstructorWord == 0x2350D);
static_assert(HiddenAudioModeEnterHandlerWord == 0x2357A);
static_assert(HiddenAudioConfirmHandlerWord == 0x235C3);
static_assert(HiddenAudioNavigationHandlerWord == 0x2360A);
static_assert(HiddenAudioBackHandlerWord == 0x236BB);
static_assert(HiddenAudioHelpHandlerWord == 0x236D9);
static_assert(HiddenAudioAbcHandlerWord == 0x23704);
static_assert(hidden_audio_back_target() == ModeId::MainMenu);

static_assert(HiddenAudioInputMask == 0x0520);
static_assert(HiddenAudioNeutralBase == 0x0500);
static_assert(HiddenAudioDownBit == 0x0020);
static_assert(hidden_audio_input_gate(0x0520));
static_assert(!hidden_audio_input_gate(0x0500));
static_assert(hidden_audio_selector_index(0x046E) == 0);
static_assert(hidden_audio_selector_index(0x0480) == 18);
static_assert(!hidden_audio_selector_index(0x0481).has_value());

static_assert(hidden_audio_test_range(HiddenAudioTestRow::MusicSequences).first == 0x8000);
static_assert(hidden_audio_test_range(HiddenAudioTestRow::MusicSequences).last == 0x801A);
static_assert(hidden_audio_test_range(HiddenAudioTestRow::MusicSequences).count() == 27);
static_assert(hidden_audio_test_range(HiddenAudioTestRow::Row1).count() == 397);
static_assert(hidden_audio_test_range(HiddenAudioTestRow::Row2).count() == 32);
static_assert(hidden_audio_music_sequence_index(0x8000) == 0);
static_assert(hidden_audio_music_sequence_index(0x801A) == 26);
static_assert(!hidden_audio_music_sequence_index(0x801B).has_value());

static_assert(LearningAdventurePrompts.size() == 5);
static_assert(LearningAdventurePrompts[0].event_id == 0x2031);
static_assert(LearningAdventurePrompts[0].resource_sequence[0] == 0xC0BC);
static_assert(LearningAdventurePrompts[1].event_id == 0x202E);
static_assert(LearningAdventurePrompts[2].event_id == 0x202D);
static_assert(LearningAdventurePrompts[3].event_id == 0x2030);
static_assert(LearningAdventurePrompts[4].event_id == 0x202F);
static_assert(LearningAdventurePrompts[4].resource_sequence[0] == 0xC0B9);
static_assert(LearningAdventurePrompts[4].resource_sequence[1] == 0xC0BB);
static_assert(learning_adventure_prompt_for_index(0)->event_id == 0x2031);
static_assert(!learning_adventure_prompt_for_index(5).has_value());

static_assert(LearningAdventureSelectorDescriptorWord == 0xB448);
static_assert(LearningAdventureSelectorEntryCount == 5);
static_assert(LearningAdventureSelectorExitTarget == ModeId::MainMenu);
static_assert(LearningAdventureSelectorAbcTarget == ModeId::LearningZoneDifficulty);
static_assert(learning_adventure_activity_for_index(0) == LearningAdventureActivity::Friend);
static_assert(learning_adventure_activity_for_index(4) == LearningAdventureActivity::Funshine);
static_assert(!learning_adventure_activity_for_index(5).has_value());
static_assert(PersistentState::completion_mask(
    persistent_activity(LearningAdventureActivity::Bedtime)
) == 0x0040);

static_assert(PersistentState::persistent_completion_bits_from_compact(0x01) == 0x0008);
static_assert(PersistentState::persistent_completion_bits_from_compact(0x02) == 0x0010);
static_assert(PersistentState::persistent_completion_bits_from_compact(0x04) == 0x0020);
static_assert(PersistentState::persistent_completion_bits_from_compact(0x08) == 0x0040);
static_assert(PersistentState::persistent_completion_bits_from_compact(0x10) == 0x0080);
static_assert(PersistentState::persistent_completion_bits_from_compact(0x1F) == 0x00F8);

constexpr bool compact_completion_merge_flow() {
    PersistentState state{PersistentState::MusicEnabledMask};
    state.merge_compact_adventure_completion(0x05);
    return state.music_enabled()
        && state.adventure_complete(AdventureActivity::Friend)
        && state.adventure_complete(AdventureActivity::Tenderheart)
        && !state.adventure_complete(AdventureActivity::Share)
        && state.raw() == 0x002C;
}
static_assert(compact_completion_merge_flow());

constexpr PersistentState selector_progress{0x0028}; // Friend + Tenderheart complete.
static_assert(LearningAdventureSelectorState{0}.selected_activity_complete(selector_progress));
static_assert(!LearningAdventureSelectorState{1}.selected_activity_complete(selector_progress));
static_assert(LearningAdventureSelectorState{2}.selected_activity_complete(selector_progress));
static_assert(LearningAdventureSelectorState{4}.selected_mode_family()->count == 2);
static_assert(!share_variant_selector_bit(PersistentState{}));
static_assert(share_variant_selector_bit(PersistentState{PersistentState::DifficultyMask}));
static_assert(!funshine_variant_selector_parity(0, 0));
static_assert(funshine_variant_selector_parity(1, 0));
static_assert(funshine_variant_selector_parity(0, 1));
static_assert(!funshine_variant_selector_parity(1, 1));
static_assert(share_variant_mode(PersistentState{}) == ModeId::ShareA);
static_assert(share_variant_mode(
    PersistentState{PersistentState::DifficultyMask}
) == ModeId::ShareB);
static_assert(funshine_variant_mode(0, 0) == ModeId::FunshineB);
static_assert(funshine_variant_mode(1, 0) == ModeId::FunshineA);
static_assert(funshine_variant_mode(0, 1) == ModeId::FunshineA);
static_assert(funshine_variant_mode(1, 1) == ModeId::FunshineB);

static_assert(learning_adventure_mode_family(LearningAdventureActivity::Friend).count == 1);
static_assert(learning_adventure_mode_family(LearningAdventureActivity::Friend)[0] == ModeId::FriendMatching);
static_assert(learning_adventure_mode_family(LearningAdventureActivity::Share).count == 2);
static_assert(learning_adventure_mode_family(LearningAdventureActivity::Share)[0] == ModeId::ShareA);
static_assert(learning_adventure_mode_family(LearningAdventureActivity::Share)[1] == ModeId::ShareB);
static_assert(learning_adventure_mode_family(LearningAdventureActivity::Funshine).count == 2);
static_assert(learning_zone_mode_family(LearningZoneActivity::AlphabetAdventure).count == 1);
static_assert(learning_zone_mode_family(LearningZoneActivity::NumberMatching).count == 2);
static_assert(learning_zone_mode_family(LearningZoneActivity::ShapeSorter).count == 4);
static_assert(learning_zone_mode_family(LearningZoneActivity::ShapeSorter)[3] == ModeId::ShapeSorterD);
static_assert(learning_zone_mode_family(LearningZoneActivity::ColorChampion)[0] == ModeId::ColorChampion);
static_assert(number_matching_mode(PersistentState{}) == ModeId::NumberMatchingA);
static_assert(number_matching_mode(PersistentState{PersistentState::TwoPlayerMask})
    == ModeId::NumberMatchingB);
static_assert(learning_zone_target(
    LearningZoneSelectorChoice::NumberMatching,
    PersistentState{}
) == ModeId::NumberMatchingA);
static_assert(learning_zone_target(
    LearningZoneSelectorChoice::NumberMatching,
    PersistentState{PersistentState::TwoPlayerMask}
) == ModeId::NumberMatchingB);
static_assert(learning_zone_target(
    LearningZoneSelectorChoice::ShapeSorter,
    PersistentState{},
    3
) == ModeId::ShapeSorterD);

static_assert(feedback_screen_role(ModeId::StartupTransition)
    == FeedbackScreenRole::StartupTransition);
static_assert(feedback_screen_role(ModeId::FriendCompletionInterstitial)
    == FeedbackScreenRole::AdventureCompletionInterstitial);
static_assert(feedback_screen_role(ModeId::NewGameTransition)
    == FeedbackScreenRole::NewAdventureTransition);
static_assert(feedback_screen_role(ModeId::RatingCategory0)
    == FeedbackScreenRole::ActivityRating);
static_assert(feedback_screen_role(ModeId::AllAdventureActivitiesComplete)
    == FeedbackScreenRole::AllAdventureComplete);
static_assert(!feedback_screen_role(ModeId::MainMenu).has_value());
static_assert(feedback_fixed_target(ModeId::StartupTransition) == ModeId::MainMenu);
static_assert(feedback_fixed_target(ModeId::AllAdventureActivitiesComplete) == ModeId::MainMenu);
static_assert(feedback_fixed_target(ModeId::RatingCategory2) == ModeId::PostActivityMenu);
static_assert(!feedback_fixed_target(ModeId::FriendCompletionInterstitial).has_value());
static_assert(post_activity_target(
    PostActivityChoice::ReturnToSelector, true, ModeId::FriendMatching
) == ModeId::LearningAdventureSelector);
static_assert(post_activity_target(
    PostActivityChoice::ReturnToSelector, false, ModeId::AlphabetAdventure
) == ModeId::LearningZoneSelector);
static_assert(post_activity_target(
    PostActivityChoice::ReplayCurrentActivity, true, ModeId::FriendMatching
) == ModeId::FriendMatching);
static_assert(ResultCategoryMapperWord == 0x295B9);
static_assert(AdventureCompletionPersistTransitionWord == 0x29614);
static_assert(AdventureAllCompleteCheckWord == 0x295EC);
static_assert(SavedCurrentActivityModeGlobal == 0x21FA);
static_assert(PersistentSettingsProgressGlobal == 0x21FD);

static_assert(to_underlying(rating_mode(RatingCategory::Category0)) == 0x22);
static_assert(to_underlying(rating_mode(RatingCategory::Category1)) == 0x23);
static_assert(to_underlying(rating_mode(RatingCategory::Category2)) == 0x21);
static_assert(to_underlying(rating_mode(RatingCategory::Category3)) == 0x26);
static_assert(to_underlying(rating_mode(0)) == 0x22);
static_assert(to_underlying(rating_mode(3)) == 0x26);

static_assert(post_game_transition(false)
    == ModeTransitionRequest{ModeId::PostActivityMenu, 0x0804});
static_assert(post_game_transition(true)
    == ModeTransitionRequest{ModeId::AllAdventureActivitiesComplete, 0x0804});

static_assert(learning_adventure_entry(PersistentState{}) == ModeId::AdventureDifficulty);
static_assert(learning_adventure_entry(PersistentState{0x0100}) == ModeId::NewGameContinue);
static_assert(new_game_continue_target(false) == ModeId::AdventureDifficulty);
static_assert(new_game_continue_target(true) == ModeId::LearningAdventureSelector);
static_assert(main_menu_target(MainMenuChoice::LearningAdventure, PersistentState{})
    == ModeId::AdventureDifficulty);
static_assert(main_menu_target(MainMenuChoice::LearningAdventure, PersistentState{0x0100})
    == ModeId::NewGameContinue);
static_assert(main_menu_target(MainMenuChoice::LearningZone, PersistentState{})
    == ModeId::LearningZoneDifficulty);
static_assert(main_menu_target(MainMenuChoice::Options, PersistentState{})
    == ModeId::MusicOptions);
static_assert(ModeBackgroundMusicGateWord == 0x24EFD);
static_assert(SequencePlaybackServiceWord == 0x1C7D1);
static_assert(!mode_background_music_plan(PersistentState{}).playback_enabled);
static_assert(mode_background_music_plan(
    PersistentState{PersistentState::MusicEnabledMask}
).playback_enabled);
static_assert(mode_background_music_plan(PersistentState{}).playback_service_word
    == 0x1C7D1);
static_assert(hidden_audio_test_entry(ModeId::MainMenu, 2) == ModeId::HiddenAudioTest);
static_assert(!hidden_audio_test_entry(ModeId::MainMenu, 1).has_value());
static_assert(!hidden_audio_test_entry(ModeId::MusicOptions, 2).has_value());
static_assert(LearningZoneRatingMapperWord == 0x295B9);
static_assert(learning_zone_rating_mode(3) == ModeId::RatingCategory3);
static_assert(learning_zone_rating_mode(2) == ModeId::RatingCategory0);
static_assert(learning_zone_rating_mode(1) == ModeId::RatingCategory2);
static_assert(learning_zone_rating_mode(0) == ModeId::RatingCategory1);
static_assert(learning_zone_rating_mode(99) == ModeId::RatingCategory1);

static_assert(NumberMatchingRatingMetricP1Word == 0x0016);
static_assert(NumberMatchingRatingMetricP2Word == 0x0017);
static_assert(NumberMatchingRatingCallWord == 0x13F50);
static_assert(number_matching_rating_code(false, 1) == LearningZoneRatingCode::Code2);
static_assert(number_matching_rating_code(false, 2) == LearningZoneRatingCode::Code1);
static_assert(number_matching_rating_code(false, 4) == LearningZoneRatingCode::Code1);
static_assert(number_matching_rating_code(false, 5) == LearningZoneRatingCode::Code0);
static_assert(number_matching_rating_code(true, 2, 3) == LearningZoneRatingCode::Code2);
static_assert(number_matching_rating_code(true, 3, 3) == LearningZoneRatingCode::Code1);
static_assert(number_matching_rating_code(true, 4, 3) == LearningZoneRatingCode::Code0);

static_assert(ShapeSorterRatingMetricP1Word == 0x0031);
static_assert(ShapeSorterRatingMetricP2Word == 0x003F);
static_assert(ShapeSorterRatingCallWord == 0x22884);
static_assert(shape_sorter_rating_code(false, 4) == LearningZoneRatingCode::Code2);
static_assert(shape_sorter_rating_code(false, 5) == LearningZoneRatingCode::Code1);
static_assert(shape_sorter_rating_code(false, 10) == LearningZoneRatingCode::Code1);
static_assert(shape_sorter_rating_code(false, 11) == LearningZoneRatingCode::Code0);
static_assert(shape_sorter_rating_code(true, 1, 2) == LearningZoneRatingCode::Code2);
static_assert(shape_sorter_rating_code(true, 2, 2) == LearningZoneRatingCode::Code1);
static_assert(shape_sorter_rating_code(true, 3, 2) == LearningZoneRatingCode::Code0);

static_assert(AlphabetRatingMetricP1Word == 0x008A);
static_assert(AlphabetRatingMetricP2Word == 0x008B);
static_assert(AlphabetRatingCallWord == 0x1942B);
static_assert(alphabet_rating_code(Difficulty::Easy, false, 4)
    == LearningZoneRatingCode::Code0);
static_assert(alphabet_rating_code(Difficulty::Easy, false, 5)
    == LearningZoneRatingCode::Code1);
static_assert(alphabet_rating_code(Difficulty::Easy, false, 7)
    == LearningZoneRatingCode::Code1);
static_assert(alphabet_rating_code(Difficulty::Easy, false, 8)
    == LearningZoneRatingCode::Code2);
static_assert(alphabet_rating_code(Difficulty::Difficult, false, 6)
    == LearningZoneRatingCode::Code0);
static_assert(alphabet_rating_code(Difficulty::Difficult, false, 7)
    == LearningZoneRatingCode::Code1);
static_assert(alphabet_rating_code(Difficulty::Difficult, false, 11)
    == LearningZoneRatingCode::Code1);
static_assert(alphabet_rating_code(Difficulty::Difficult, false, 12)
    == LearningZoneRatingCode::Code2);
static_assert(alphabet_rating_code(Difficulty::Easy, true, 4, 4)
    == LearningZoneRatingCode::Code3);
static_assert(alphabet_rating_code(Difficulty::Easy, true, 8, 7)
    == LearningZoneRatingCode::Code2);
static_assert(alphabet_rating_code(Difficulty::Easy, true, 8, 8)
    == LearningZoneRatingCode::Code1);
static_assert(alphabet_rating_code(Difficulty::Easy, true, 7, 8)
    == LearningZoneRatingCode::Code0);

static_assert(ColorChampionRatingMetricP1Word == 0x0043);
static_assert(ColorChampionRatingMetricP2Word == 0x0044);
static_assert(ColorChampionRatingCallWord == 0x184E0);
static_assert(color_champion_rating_code(Difficulty::Easy, false, 2)
    == LearningZoneRatingCode::Code0);
static_assert(color_champion_rating_code(Difficulty::Easy, false, 3)
    == LearningZoneRatingCode::Code1);
static_assert(color_champion_rating_code(Difficulty::Easy, false, 4)
    == LearningZoneRatingCode::Code1);
static_assert(color_champion_rating_code(Difficulty::Easy, false, 5)
    == LearningZoneRatingCode::Code2);
static_assert(color_champion_rating_code(Difficulty::Difficult, false, 4)
    == LearningZoneRatingCode::Code0);
static_assert(color_champion_rating_code(Difficulty::Difficult, false, 5)
    == LearningZoneRatingCode::Code1);
static_assert(color_champion_rating_code(Difficulty::Difficult, false, 7)
    == LearningZoneRatingCode::Code1);
static_assert(color_champion_rating_code(Difficulty::Difficult, false, 8)
    == LearningZoneRatingCode::Code2);
static_assert(color_champion_rating_code(Difficulty::Easy, true, 2, 2)
    == LearningZoneRatingCode::Code3);
static_assert(color_champion_rating_code(Difficulty::Easy, true, 2, 3)
    == LearningZoneRatingCode::Code0);
static_assert(color_champion_rating_code(Difficulty::Easy, true, 3, 3)
    == LearningZoneRatingCode::Code1);
static_assert(color_champion_rating_code(Difficulty::Easy, true, 4, 3)
    == LearningZoneRatingCode::Code2);

static_assert(SharedPlayerCountConfirmHandlerWord == 0x18ADF);
constexpr bool shared_player_count_mutation_flow() {
    PersistentState state{};
    if (choose_adventure_player_count(state, true)
            != ModeId::LearningAdventureSelector
        || !state.two_player()) {
        return false;
    }
    if (choose_adventure_player_count(state, false)
            != ModeId::LearningAdventureSelector
        || state.two_player()) {
        return false;
    }
    return choose_learning_zone_player_count(state, true)
        == ModeId::LearningZoneSelector
        && state.two_player();
}
static_assert(shared_player_count_mutation_flow());

static_assert(LearningZonePlayerCountGateWord == 0x2B8A3);
static_assert(GpioPortCRegister == 0x3D0B);
static_assert(GpioPortCIoc5Mask == 0x0020);
static_assert(!learning_zone_player_count_available(0x0000));
static_assert(learning_zone_player_count_available(0x0020));
static_assert(learning_zone_player_count_available(0xFFFF));
static_assert(learning_zone_after_difficulty(false) == ModeId::LearningZoneSelector);
static_assert(learning_zone_after_difficulty(true) == ModeId::LearningZonePlayerCount);

constexpr bool learning_zone_gpio_gate_flow() {
    PersistentState state{};
    auto target = choose_learning_zone_difficulty_from_gpio(
        state, Difficulty::Difficult, 0x0000
    );
    if (target != ModeId::LearningZoneSelector || !state.difficult()) {
        return false;
    }

    target = choose_learning_zone_difficulty_from_gpio(
        state, Difficulty::Easy, GpioPortCIoc5Mask
    );
    return target == ModeId::LearningZonePlayerCount && !state.difficult();
}
static_assert(learning_zone_gpio_gate_flow());

static_assert(adventure_completion_transition(AdventureActivity::Friend).compact_completion_flag == 0x01);
static_assert(adventure_completion_transition(AdventureActivity::Friend).interstitial_mode
    == ModeId::FriendCompletionInterstitial);
static_assert(adventure_completion_transition(AdventureActivity::Share).compact_completion_flag == 0x02);
static_assert(adventure_completion_transition(AdventureActivity::Tenderheart).compact_completion_flag == 0x04);
static_assert(adventure_completion_transition(AdventureActivity::Bedtime).compact_completion_flag == 0x08);
static_assert(!adventure_completion_transition(AdventureActivity::Bedtime).interstitial_mode.has_value());
static_assert(adventure_completion_transition(AdventureActivity::Funshine).compact_completion_flag == 0x10);
static_assert(adventure_completion_transition(AdventureActivity::Funshine).interstitial_mode
    == ModeId::FunshineCompletionInterstitial);

static_assert(FriendMatchingRules::target_pairs(Difficulty::Easy) == 9);
static_assert(FriendMatchingRules::target_pairs(Difficulty::Difficult) == 15);
static_assert(ShareBearRules::target_kites(Difficulty::Easy) == 12);
static_assert(ShareBearRules::target_kites(Difficulty::Difficult) == 18);
static_assert(TenderheartColorRules::missing_colors(Difficulty::Easy) == 4);
static_assert(TenderheartColorRules::missing_colors(Difficulty::Difficult) == 6);
static_assert(FunshineLetterRules::target_letters(Difficulty::Easy) == 12);
static_assert(FunshineLetterRules::target_letters(Difficulty::Difficult) == 16);
static_assert(AlphabetAdventureRules::target_star_buddies(Difficulty::Easy) == 10);
static_assert(AlphabetAdventureRules::target_star_buddies(Difficulty::Difficult) == 15);
static_assert(AlphabetAdventureRules::player_progress_slots(false) == 1);
static_assert(AlphabetAdventureRules::player_progress_slots(true) == 2);
static_assert(NumberMatchingRules::target_pairs(Difficulty::Easy) == 6);
static_assert(NumberMatchingRules::target_pairs(Difficulty::Difficult) == 9);
static_assert(NumberMatchingRules::player_setup_passes(false) == 1);
static_assert(NumberMatchingRules::player_setup_passes(true) == 2);
static_assert(ColorChampionRules::target_rounds(Difficulty::Easy) == 6);
static_assert(ColorChampionRules::target_rounds(Difficulty::Difficult) == 10);
static_assert(ColorChampionRules::initial_color_state(Difficulty::Easy) == 4);
static_assert(ColorChampionRules::initial_color_state(Difficulty::Difficult) == 1);
static_assert(ColorChampionRules::player_state_slots(false) == 1);
static_assert(ColorChampionRules::player_state_slots(true) == 2);

static_assert(FriendMatchingState::for_difficulty(Difficulty::Easy).target_pairs == 9);
static_assert(FriendMatchingState::for_difficulty(Difficulty::Difficult).target_pairs == 15);
static_assert(FriendMatchingMode == ModeId::FriendMatching);
static_assert(FriendMatchingControllerDescriptorWord == 0xB5D3);
static_assert(FriendMatchingProgressWord == 0x0028);
static_assert(FriendMatchingTargetWord == 0x002A);
static_assert(FriendMatchingCompletionCompareWord == 0x21A96);
static_assert(friend_matching_initial_state(Difficulty::Easy).target_pairs == 9);
static_assert(friend_matching_initial_state(Difficulty::Difficult).target_pairs == 15);

static_assert(ColorChampionMode == ModeId::ColorChampion);
static_assert(ColorChampionControllerDescriptorWord == 0xB9D8);
static_assert(ColorChampionDifficultyInitWord == 0x17E39);
static_assert(ColorChampionCompletionCompareWord == 0x181A2);
static_assert(ColorChampionCompletionPathWord == 0x18469);
static_assert(ColorChampionContinueEvent == 0x200F);
static_assert(ColorChampionTargetRoundsWord == 0x0033);
static_assert(ColorChampionCompletedRoundsWord == 0x0034);
static_assert(ColorChampionPlayer1StateWord == 0x0043);
static_assert(ColorChampionPlayer2StateWord == 0x0044);
static_assert(ColorChampionColorStateWord == 0x0045);
static_assert(color_champion_branch_action(ColorChampionState{6, 5, 0, 0, 4})
    == ColorChampionBranchAction::EmitContinueEvent200F);
static_assert(color_champion_branch_action(ColorChampionState{6, 6, 0, 0, 4})
    == ColorChampionBranchAction::EnterCompletionPath18469);

static_assert(FriendMatchingState{9, 9}.complete());
static_assert(!FriendMatchingState{8, 9}.complete());
static_assert(FriendMatchingState{8, 9}.progress_action()
    == FriendMatchingState::ProgressAction::ContinueBoard);
static_assert(FriendMatchingState{9, 9}.progress_action()
    == FriendMatchingState::ProgressAction::CompleteActivity);

static_assert(BedtimeNumberState::choose_requested_number(Difficulty::Easy, 0) == 8);
static_assert(BedtimeNumberState::choose_requested_number(Difficulty::Easy, 5) == 10);
static_assert(BedtimeNumberState::choose_requested_number(Difficulty::Difficult, 0) == 11);
static_assert(BedtimeNumberState::choose_requested_number(Difficulty::Difficult, 19) == 20);

static_assert(AlphabetAdventureState::active_player_progress_slots(false) == 1);
static_assert(AlphabetAdventureState::active_player_progress_slots(true) == 2);
static_assert(NumberMatchingState::player_setup_passes(false) == 1);
static_assert(NumberMatchingState::player_setup_passes(true) == 2);
static_assert(TenderheartMode == ModeId::TenderheartColors);
static_assert(TenderheartPrimaryDescriptorWord == 0xBD91);
static_assert(TenderheartRelatedDescriptors[0] == 0xB5AB);
static_assert(TenderheartRelatedDescriptors[1] == 0xB6BD);
static_assert(TenderheartSharedStateFirstWord == 0x0008);
static_assert(TenderheartSharedStateLastWord == 0x0011);
static_assert(TenderheartRuntimeContract::for_difficulty(Difficulty::Easy)
    .missing_color_target == 4);
static_assert(TenderheartRuntimeContract::for_difficulty(Difficulty::Difficult)
    .missing_color_target == 6);

static_assert(BedtimeMode == ModeId::BedtimeNumbers);
static_assert(BedtimeControllerDescriptorWord == 0xB7B9);
static_assert(BedtimeRequestedNumberGeneratorWord == 0x1E5C4);
static_assert(BedtimeRequestedNumberGlobal == 0x0057);
static_assert(BedtimeRawPopulationStateFirstWord == 0x0064);
static_assert(BedtimeRawPopulationStateLastWord == 0x0067);
static_assert(bedtime_requested_number(Difficulty::Easy, 0) == 8);
static_assert(bedtime_requested_number(Difficulty::Difficult, 19) == 20);

static_assert(FunshineModes[0] == ModeId::FunshineA);
static_assert(FunshineModes[1] == ModeId::FunshineB);
static_assert(FunshineControllerDescriptorWord == 0xBAEA);
static_assert(FunshineTargetLettersGlobal == 0x0020);
static_assert(FunshinePerObjectStateFirstWord == 0x001B);
static_assert(FunshinePerObjectStateLastWord == 0x001C);
static_assert(funshine_target_letters(Difficulty::Easy) == 12);
static_assert(funshine_target_letters(Difficulty::Difficult) == 16);

static_assert(AlphabetAdventureMode == ModeId::AlphabetAdventure);
static_assert(AlphabetAdventureControllerDescriptorWord == 0xBD1F);
static_assert(AlphabetAdventureInitializerWord == 0x2AD74);
static_assert(AlphabetPlayer1ProgressWord == 0x008A);
static_assert(AlphabetPlayer2ProgressWord == 0x008B);
static_assert(AlphabetAdventureRuntimeContract::for_settings(
    Difficulty::Easy, false
).target_star_buddies == 10);
static_assert(AlphabetAdventureRuntimeContract::for_settings(
    Difficulty::Difficult, true
).target_star_buddies == 15);
static_assert(AlphabetAdventureRuntimeContract::for_settings(
    Difficulty::Difficult, true
).active_player_progress_slots == 2);

static_assert(NumberMatchingModes[0] == ModeId::NumberMatchingA);
static_assert(NumberMatchingModes[1] == ModeId::NumberMatchingB);
static_assert(NumberMatchingControllerDescriptors[0] == 0xBA2C);
static_assert(NumberMatchingControllerDescriptors[1] == 0xBBC2);
static_assert(NumberMatchingInitializerWord == 0x25316);
static_assert(NumberMatchingPlayerSetupWord == 0x2536E);
static_assert(number_matching_runtime_mode(false) == ModeId::NumberMatchingA);
static_assert(number_matching_runtime_mode(true) == ModeId::NumberMatchingB);
static_assert(NumberMatchingRuntimeContract::for_settings(
    Difficulty::Easy, false
).target_pairs == 6);
static_assert(NumberMatchingRuntimeContract::for_settings(
    Difficulty::Difficult, true
).target_pairs == 9);
static_assert(NumberMatchingRuntimeContract::for_settings(
    Difficulty::Difficult, true
).player_setup_passes == 2);

static_assert(ShareBearSetupWord == 0x1129B);
static_assert(ShareBearGeneratorWord0 == 0x11609);
static_assert(ShareBearGeneratorWord1 == 0x117DF);
static_assert(ShareBearDynamicObjectDescriptorWord == 0xB500);
static_assert(ShareBearStateBlockFirstWord == 0x0080);
static_assert(ShareBearStateBlockLastWord == 0x0095);
static_assert(ShareBearRawState0080 == 0x0080);
static_assert(ShareBearRawState0081 == 0x0081);
static_assert(ShareBearEventMaskWord == 0x0093);
static_assert(share_bear_b500_emits(0x201D));
static_assert(share_bear_b500_emits(0x201E));
static_assert(share_bear_b500_emits(0x201F));
static_assert(share_bear_b500_emits(0x2034));
static_assert(!share_bear_b500_emits(0x2004));

constexpr auto share_easy = ShareBearRuntimeState::for_difficulty(Difficulty::Easy);
constexpr auto share_difficult =
    ShareBearRuntimeState::for_difficulty(Difficulty::Difficult);
static_assert(share_easy.target_kites == 12);
static_assert(share_difficult.target_kites == 18);
static_assert(share_easy.raw_0080 == 0);
static_assert(share_easy.raw_0081 == 0);
static_assert(share_easy.event_mask == 0);

constexpr bool share_generator_counters_increment() {
    auto state = ShareBearRuntimeState::for_difficulty(Difficulty::Easy);
    state.generator_increment_0080();
    state.generator_increment_0080();
    state.generator_increment_0081();
    return state.raw_0080 == 2 && state.raw_0081 == 1;
}
static_assert(share_generator_counters_increment());

static_assert(ShapeSorterInitializerWord == 0x2B4B5);
static_assert(ShapeSorterCompanionDescriptorWord == 0xBE45);
static_assert(ShapeSorterFallingDescriptorWord == 0xBAB8);
static_assert(ShapeSorterFallingObjectCount == 4);
static_assert(ShapeSorterEvent2004 == 0x2004);
static_assert(ShapeSorterEvent2010 == 0x2010);
static_assert(ShapeSorterBab8AudioReleasedHandlerWord == 0x27E98);
static_assert(ShapeSorterBab8ConfigureHandlerWord == 0x27F77);
static_assert(ShapeSorterBab8ChildHandleOffset == 0x0001);
static_assert(ShapeSorterBab8FeedbackHandleOffset == 0x0004);
static_assert(ShapeSorterCoordinatorDescriptorWord == 0xB8E1);
static_assert(ShapeSorterEvent2010ReceiverHandlerWord == 0x232BD);
static_assert(ShapeSorterCoordinatorReadyBaseOffset == 0x001A);
static_assert(shape_sorter_event2010_write_offset(0) == 0x001A);
static_assert(shape_sorter_event2010_write_offset(1) == 0x001B);
static_assert(shape_sorter_event2010_effect(1).coordinator_word_offset == 0x001B);
static_assert(shape_sorter_event2010_effect(1).value == 1);
static_assert(ShapeSorterCoordinatorGenerated0Offset == 0x001C);
static_assert(ShapeSorterCoordinatorGenerated1Offset == 0x001D);
static_assert(ShapeSorterCoordinatorReference0Offset == 0x001E);
static_assert(ShapeSorterCoordinatorReference1Offset == 0x001F);
static_assert(ShapeSorterCoordinatorDirection0Offset == 0x0020);
static_assert(ShapeSorterCoordinatorDirection1Offset == 0x0021);
static_assert(ShapeSorterCoordinatorState22Offset == 0x0022);
static_assert(ShapeSorterCoordinatorPairUpdateWord == 0x2324A);
static_assert(shape_sorter_direction_compare(9, 5) == 1);
static_assert(shape_sorter_direction_compare(5, 9) == -1);
static_assert(shape_sorter_direction_compare(5, 5) == 0);
static_assert(ShapeSorterSharedStateWord0 == 0x0010);
static_assert(ShapeSorterSharedStateWord1 == 0x0011);
static_assert(is_shape_sorter_mode(ModeId::ShapeSorterA));
static_assert(is_shape_sorter_mode(ModeId::ShapeSorterD));
static_assert(!is_shape_sorter_mode(ModeId::ColorChampion));
static_assert(shape_sorter_runtime_layout(ModeId::ShapeSorterC).falling_object_count == 4);

static_assert(ColorChampionObjectStateServiceWord == 0x0EF45);
static_assert(ColorChampionProvenPlacements.size() == 4);
static_assert(ColorChampionProvenPlacements[0].resource_type_id == 0x0431);
static_assert(ColorChampionProvenPlacements[0].x == 0x0060);
static_assert(ColorChampionProvenPlacements[3].resource_type_id == 0x0434);
static_assert(ColorChampionProvenPlacements[3].x == 0x0120);
static_assert(ColorChampionProvenPlacements[3].y == 0x0050);
static_assert(is_proven_color_champion_resource_type(0x0432));
static_assert(!is_proven_color_champion_resource_type(0x0435));
static_assert(color_champion_placement(0x0433)->x == 0x00E0);

static_assert(ColorChampionState::for_difficulty(Difficulty::Easy).target_rounds == 6);
static_assert(ColorChampionState::for_difficulty(Difficulty::Easy).color_state == 4);
static_assert(ColorChampionState::for_difficulty(Difficulty::Difficult).target_rounds == 10);
static_assert(ColorChampionState::for_difficulty(Difficulty::Difficult).color_state == 1);
static_assert(ColorChampionState::active_player_state_slots(false) == 1);
static_assert(ColorChampionState::active_player_state_slots(true) == 2);
static_assert(ColorChampionState{6, 6, 0, 0, 4}.complete());
static_assert(!ColorChampionState{10, 9, 0, 0, 1}.complete());
static_assert(ColorChampionState{6, 6, 0, 0, 4}.progress_action()
    == ColorChampionState::ProgressAction::CompleteActivity);
static_assert(ColorChampionState{10, 9, 0, 0, 1}.progress_action()
    == ColorChampionState::ProgressAction::ContinueActivity);

constexpr bool persistent_state_round_trip() {
    PersistentState state{};
    state.set_difficult(true);
    state.set_two_player(true);
    state.set_music_enabled(true);
    state.set_continue_available(true);
    state.set_adventure_complete(AdventureActivity::Friend);
    state.set_adventure_complete(AdventureActivity::Share);
    state.set_adventure_complete(AdventureActivity::Tenderheart);
    state.set_adventure_complete(AdventureActivity::Bedtime);
    state.set_adventure_complete(AdventureActivity::Funshine);
    return state.difficult()
        && state.two_player()
        && state.music_enabled()
        && state.continue_available()
        && state.all_adventure_activities_complete()
        && state.raw() == 0x01FF;
}

static_assert(persistent_state_round_trip());

constexpr bool adventure_completion_flow() {
    PersistentState state{0x0100};
    if (record_adventure_completion(state, AdventureActivity::Friend)
        != ModeId::FriendCompletionInterstitial) {
        return false;
    }
    if (record_adventure_completion(state, AdventureActivity::Share)
        != ModeId::ShareCompletionInterstitial) {
        return false;
    }
    if (record_adventure_completion(state, AdventureActivity::Tenderheart)
        != ModeId::TenderheartCompletionInterstitial) {
        return false;
    }
    if (record_adventure_completion(state, AdventureActivity::Funshine)
        != ModeId::FunshineCompletionInterstitial) {
        return false;
    }

    // The four interstitial activities still run the common completion check
    // after their transition screen. Bedtime performs that check immediately.
    if (post_adventure_completion_target(state) != ModeId::PostActivityMenu) {
        return false;
    }
    return record_adventure_completion(state, AdventureActivity::Bedtime)
        == ModeId::AllAdventureActivitiesComplete;
}

static_assert(adventure_completion_flow());

constexpr bool menu_saved_state_flow() {
    PersistentState state{};

    if (choose_adventure_difficulty(state, Difficulty::Difficult)
        != ModeId::NewGameTransition || !state.difficult()) {
        return false;
    }
    if (establish_new_adventure_progress(state)
        != ModeId::LearningAdventureSelector || !state.continue_available()) {
        return false;
    }
    if (choose_learning_zone_difficulty(state, Difficulty::Easy, true)
        != ModeId::LearningZonePlayerCount || state.difficult()) {
        return false;
    }
    if (choose_learning_zone_player_count(state, true)
        != ModeId::LearningZoneSelector || !state.two_player()) {
        return false;
    }
    if (choose_music_enabled(state, true)
        != ModeId::MainMenu || !state.music_enabled()) {
        return false;
    }
    if (choose_music_enabled(state, false)
        != ModeId::MainMenu || state.music_enabled()) {
        return false;
    }
    return true;
}

static_assert(menu_saved_state_flow());

constexpr bool b99c_new_game_transition_flow() {
    PersistentState state{};
    const auto target = complete_new_adventure_transition(state);
    return target == ModeId::LearningAdventureSelector
        && state.continue_available();
}

static_assert(b99c_new_game_transition_flow());

constexpr bool hidden_audio_test_state_round_trip() {
    HiddenAudioTestState state{};
    if (!state.selection_in_range() || state.selected_id() != 0x8000) {
        return false;
    }

    state.next_id_wrapped();
    if (state.selected_id() != 0x8001) {
        return false;
    }

    state.select_row(HiddenAudioTestRow::Row1);
    if (!state.selection_in_range() || state.selected_id() != 0x2000) {
        return false;
    }
    state.set_selected_id(0x2100);
    if (state.selected_id() != 0x2100) {
        return false;
    }

    state.select_row(HiddenAudioTestRow::MusicSequences);
    if (state.selected_id() != 0x8001) {
        return false; // independent row selection must be preserved
    }
    state.previous_id_wrapped();
    if (state.selected_id() != 0x8000) {
        return false;
    }
    state.previous_id_wrapped();
    if (state.selected_id() != 0x801A) {
        return false;
    }

    const auto music = hidden_audio_audition_plan(state);
    if (music.kind != HiddenAudioAuditionKind::MusicSequence
        || music.selected_id != 0x801A
        || music.reset_service_word != StopResetSequenceServiceWord
        || music.playback_service_word != PlaySequenceServiceWord) {
        return false;
    }

    state.select_row(HiddenAudioTestRow::Row2);
    const auto effect = hidden_audio_audition_plan(state);
    return state.selection_in_range()
        && state.selected_id() == 0xC000
        && effect.kind == HiddenAudioAuditionKind::EffectAudio
        && effect.reset_service_word == ResetEffectSlotServiceWord
        && effect.playback_service_word == care::runtime::EffectAudioServiceWord;
}

static_assert(hidden_audio_test_state_round_trip());

int main() {
    std::array<std::uint16_t, 1> frame_wallpaper_tilemap{0};
    std::array<std::uint16_t, 1> frame_unused_attributes{0};
    std::array<std::uint8_t, 16> frame_graphics{};
    frame_graphics.fill(0x55);
    std::array<std::uint16_t, care::graphics::FullPaletteWords> frame_palette{};
    frame_palette.fill(care::graphics::SpgTransparentPixel);
    frame_palette[1] = 0x7C00;

    const care::graphics::SpgPageScanlineSource frame_page1{
        .state = {
            .x_scroll = 0,
            .y_scroll = 0,
            .attributes = 0,
            .control = static_cast<std::uint16_t>(
                care::graphics::PageEnableMask
                | care::graphics::PageUseGlobalAttributesMask
                | care::graphics::PageWallpaperMask
            ),
            .graphics_segment = 0,
            .blend_register = 0,
        },
        .tilemap_words = frame_wallpaper_tilemap,
        .attribute_words = frame_unused_attributes,
        .row_scroll_value = 0,
    };
    const care::graphics::SpgPageScanlineSource frame_page2{};
    const care::graphics::SpgSpriteScanlineSource frame_sprites{};

    const auto logical_frame = care::graphics::render_spg_logical_frame(
        frame_page1,
        frame_page2,
        frame_sprites,
        frame_graphics,
        frame_palette
    );
    assert(logical_frame.ok());
    assert(logical_frame.pixels.size() == care::graphics::SpgLogicalFramePixels);
    assert(logical_frame.scanline(0).size() == care::graphics::SpgLogicalFrameWidth);
    assert(logical_frame.scanline(255).size() == care::graphics::SpgLogicalFrameWidth);
    assert(logical_frame.scanline(256).empty());
    assert(logical_frame.pixels.front() == 0x7C00);
    assert(logical_frame.pixels.back() == 0x7C00);

    auto unsupported_frame_page1 = frame_page1;
    unsupported_frame_page1.state.control = static_cast<std::uint16_t>(
        unsupported_frame_page1.state.control
        | care::graphics::PageHiColorMask
    );
    const auto unsupported_frame = care::graphics::render_spg_logical_frame(
        unsupported_frame_page1,
        frame_page2,
        frame_sprites,
        frame_graphics,
        frame_palette
    );
    assert(!unsupported_frame.ok());
    assert(unsupported_frame.failed_scanline == 0);
    assert(unsupported_frame.failed_layer
        == care::graphics::SpgSceneRenderFailedLayer::Page1);

    std::array<std::uint16_t, 64> scene_page1_tilemap{};
    scene_page1_tilemap.fill(0);
    std::array<std::uint16_t, 64> scene_page2_tilemap{};
    scene_page2_tilemap.fill(1);
    std::array<std::uint16_t, 1> scene_unused_attributes{0};

    std::array<std::uint8_t, 48> scene_graphics{};
    scene_graphics[0] = 0x55;
    scene_graphics[1] = 0x55;
    scene_graphics[16] = 0xAA;
    scene_graphics[17] = 0xAA;
    scene_graphics[32] = 0xFF;
    scene_graphics[33] = 0xFF;

    std::array<std::uint16_t, care::graphics::FullPaletteWords> scene_palette{};
    scene_palette.fill(care::graphics::SpgTransparentPixel);
    scene_palette[1] = 0x7C00;
    scene_palette[2] = 0x03E0;
    scene_palette[3] = 0x001F;

    const auto scene_page_control = static_cast<std::uint16_t>(
        care::graphics::PageEnableMask
        | care::graphics::PageUseGlobalAttributesMask
    );
    const care::graphics::SpgPageScanlineSource scene_page1{
        .state = {
            .x_scroll = 0,
            .y_scroll = 0,
            .attributes = 0,
            .control = scene_page_control,
            .graphics_segment = 0,
            .blend_register = 0,
        },
        .tilemap_words = scene_page1_tilemap,
        .attribute_words = scene_unused_attributes,
        .row_scroll_value = 0,
    };
    const care::graphics::SpgPageScanlineSource scene_page2{
        .state = {
            .x_scroll = 0,
            .y_scroll = 0,
            .attributes = 0,
            .control = scene_page_control,
            .graphics_segment = 0,
            .blend_register = 0,
        },
        .tilemap_words = scene_page2_tilemap,
        .attribute_words = scene_unused_attributes,
        .row_scroll_value = 0,
    };
    const std::array<std::uint16_t, 4> scene_sprite_ram{
        2, 0, 0, 0x0000,
    };
    const care::graphics::SpgSpriteScanlineSource scene_sprites{
        .control = static_cast<std::uint16_t>(
            care::graphics::SpriteEnableMask
            | care::graphics::SpriteDirectCoordinateMask
        ),
        .graphics_segment = 0,
        .blend_register = 0,
        .sprite_ram = scene_sprite_ram,
    };

    const auto composed_scene = care::graphics::render_spg_scene_scanline(
        0,
        scene_page1,
        scene_page2,
        scene_sprites,
        scene_graphics,
        scene_palette
    );
    assert(composed_scene.ok());
    assert(composed_scene.line[0] == 0x001F);
    assert(composed_scene.line[7] == 0x001F);
    assert(composed_scene.line[8] == 0x03E0);
    assert(composed_scene.page1[0].tiles_drawn == 41);
    assert(composed_scene.page2[0].tiles_drawn == 41);
    assert(composed_scene.sprites[0].sprites_drawn == 1);

    std::array<std::uint16_t, 4> synthetic_sprite_ram{
        1, // tile
        0, // direct X
        0, // direct Y
        0x0000, // 2-bpp, 8x8, priority 0
    };
    std::array<std::uint8_t, 32> synthetic_sprite_graphics{};
    synthetic_sprite_graphics[16] = 0x1B;
    synthetic_sprite_graphics[17] = 0x1B;

    std::array<std::uint16_t, care::graphics::FullPaletteWords>
        synthetic_sprite_palette{};
    synthetic_sprite_palette.fill(care::graphics::SpgTransparentPixel);
    synthetic_sprite_palette[0] = care::graphics::SpgTransparentPixel;
    synthetic_sprite_palette[1] = 0x7C00;
    synthetic_sprite_palette[2] = 0x03E0;
    synthetic_sprite_palette[3] = 0x001F;

    auto sprite_line = care::graphics::new_spg_line_buffer();
    const auto sprite_render =
        care::graphics::render_spg_sprite_priority_scanline(
            sprite_line,
            0,
            0,
            static_cast<std::uint16_t>(
                care::graphics::SpriteEnableMask
                | care::graphics::SpriteDirectCoordinateMask
            ),
            0,
            0,
            synthetic_sprite_ram,
            synthetic_sprite_graphics,
            synthetic_sprite_palette
        );
    assert(sprite_render.ok());
    assert(sprite_render.sprites_considered == 1);
    assert(sprite_render.visible_sprites == 1);
    assert(sprite_render.sprites_matching_priority == 1);
    assert(sprite_render.sprites_crossing_scanline == 1);
    assert(sprite_render.sprites_drawn == 1);
    assert(sprite_line[0] == care::graphics::SpgTransparentPixel);
    assert(sprite_line[1] == 0x7C00);
    assert(sprite_line[2] == 0x03E0);
    assert(sprite_line[3] == 0x001F);

    auto sprite_priority_line = care::graphics::new_spg_line_buffer();
    const auto sprite_priority_render =
        care::graphics::render_spg_sprite_priority_scanline(
            sprite_priority_line,
            0,
            1,
            static_cast<std::uint16_t>(
                care::graphics::SpriteEnableMask
                | care::graphics::SpriteDirectCoordinateMask
            ),
            0,
            0,
            synthetic_sprite_ram,
            synthetic_sprite_graphics,
            synthetic_sprite_palette
        );
    assert(sprite_priority_render.ok());
    assert(sprite_priority_render.sprites_matching_priority == 0);
    assert(sprite_priority_render.sprites_drawn == 0);

    static_assert(care::graphics::spg_sprite_logical_row(
        0,
        care::graphics::SpgSpritePosition{0, 0x01FE},
        8
    ) == 2);

    std::array<std::uint16_t, 64> synthetic_tilemap{};
    synthetic_tilemap.fill(0);
    std::array<std::uint16_t, 32> synthetic_attributes{};
    std::array<std::uint8_t, 16> synthetic_graphics{};
    synthetic_graphics[0] = 0x1B;
    synthetic_graphics[1] = 0x1B;

    std::array<std::uint16_t, care::graphics::FullPaletteWords> synthetic_palette{};
    synthetic_palette.fill(care::graphics::SpgTransparentPixel);
    synthetic_palette[0] = care::graphics::SpgTransparentPixel;
    synthetic_palette[1] = 0x7C00;
    synthetic_palette[2] = 0x03E0;
    synthetic_palette[3] = 0x001F;

    auto synthetic_line = care::graphics::new_spg_line_buffer();
    const care::graphics::SpgPageRuntimeState synthetic_page{
        .x_scroll = 0,
        .y_scroll = 0,
        .attributes = 0x0000,
        .control = static_cast<std::uint16_t>(
            care::graphics::PageEnableMask
            | care::graphics::PageUseGlobalAttributesMask
        ),
        .graphics_segment = 0,
        .blend_register = 0,
    };
    const auto page_render = care::graphics::render_spg_page_priority_scanline(
        synthetic_line,
        0,
        0,
        synthetic_page,
        synthetic_tilemap,
        synthetic_attributes,
        synthetic_graphics,
        synthetic_palette
    );
    assert(page_render.ok());
    assert(page_render.tiles_considered == 41);
    assert(page_render.tiles_matching_priority == 41);
    assert(page_render.tiles_drawn == 41);
    assert(synthetic_line[0] == care::graphics::SpgTransparentPixel);
    assert(synthetic_line[1] == 0x7C00);
    assert(synthetic_line[2] == 0x03E0);
    assert(synthetic_line[3] == 0x001F);
    assert(synthetic_line[5] == 0x7C00);

    auto priority_one_line = care::graphics::new_spg_line_buffer();
    const auto priority_one_render =
        care::graphics::render_spg_page_priority_scanline(
            priority_one_line,
            0,
            1,
            synthetic_page,
            synthetic_tilemap,
            synthetic_attributes,
            synthetic_graphics,
            synthetic_palette
        );
    assert(priority_one_render.ok());
    assert(priority_one_render.tiles_matching_priority == 0);
    assert(priority_one_render.tiles_drawn == 0);
    assert(priority_one_line[1] == care::graphics::SpgTransparentPixel);

    const auto expect_page_mode_error = [&](
        std::uint16_t mode_bit,
        care::graphics::SpgPageRenderError expected
    ) {
        auto line = care::graphics::new_spg_line_buffer();
        auto page = synthetic_page;
        page.control = static_cast<std::uint16_t>(page.control | mode_bit);
        const auto rendered = care::graphics::render_spg_page_priority_scanline(
            line,
            0,
            0,
            page,
            synthetic_tilemap,
            synthetic_attributes,
            synthetic_graphics,
            synthetic_palette
        );
        assert(rendered.error == expected);
        assert(rendered.tiles_considered == 0);
        assert(rendered.tiles_drawn == 0);
    };
    expect_page_mode_error(
        care::graphics::PageBitmapModeMask,
        care::graphics::SpgPageRenderError::UnsupportedBitmapMode
    );
    expect_page_mode_error(
        care::graphics::PageHorizontalCompressionMask,
        care::graphics::SpgPageRenderError::UnsupportedHorizontalCompression
    );
    expect_page_mode_error(
        care::graphics::PageVerticalCompressionMask,
        care::graphics::SpgPageRenderError::UnsupportedVerticalCompression
    );
    expect_page_mode_error(
        care::graphics::PageHiColorMask,
        care::graphics::SpgPageRenderError::UnsupportedHiColor
    );

    std::array<std::uint8_t, 0x42490> graphics_manifest_rom_bytes{};
    const auto put_graphics_word = [&graphics_manifest_rom_bytes](
        std::size_t word,
        std::uint16_t value
    ) {
        graphics_manifest_rom_bytes[word * 2U + 0U] =
            static_cast<std::uint8_t>(value);
        graphics_manifest_rom_bytes[word * 2U + 1U] =
            static_cast<std::uint8_t>(value >> 8U);
    };
    put_graphics_word(0x2123E, 0xCAFE);
    put_graphics_word(0x2123F, 0xBEEF);
    const care::rom::WordView graphics_manifest_rom{graphics_manifest_rom_bytes};
    const auto palette_source = care::graphics::read_palette_source_descriptor(
        graphics_manifest_rom,
        care::graphics::palette_descriptor_slot(graphics_roots, 5)
    );
    assert(palette_source.source_offset == 0xCAFE);
    assert(palette_source.source_segment == 0xBEEF);
    assert(palette_source.source_word_address() == 0xBEEFCAFE);
    const auto palette_bank3 = palette_source.bank(3);
    assert(palette_bank3.source_offset == 0xCB2E);
    assert(palette_bank3.source_segment == 0xBEEF);

    // Proven-only startup VM decoding: commands with unresolved operand
    // contracts stop the decoder rather than guessing their serialized width.
    std::array<std::uint8_t, 64> startup_vm_bytes{};
    const auto put_vm_word = [&startup_vm_bytes](
        std::size_t word,
        std::uint16_t value
    ) {
        startup_vm_bytes[word * 2U + 0U] = static_cast<std::uint8_t>(value);
        startup_vm_bytes[word * 2U + 1U] = static_cast<std::uint8_t>(value >> 8U);
    };

    std::size_t vmw = 0;
    put_vm_word(vmw++, static_cast<std::uint16_t>(StartupVmOpcode::LoadPalette));
    put_vm_word(vmw++, 7);
    put_vm_word(vmw++, 2);
    put_vm_word(vmw++, 9);
    put_vm_word(vmw++, StartupVmEndWord);
    put_vm_word(vmw++, static_cast<std::uint16_t>(StartupVmOpcode::WritePaletteEntry));
    put_vm_word(vmw++, 3);
    put_vm_word(vmw++, 0x7FFF);
    put_vm_word(vmw++, static_cast<std::uint16_t>(StartupVmOpcode::ConfigurePage1));
    put_vm_word(vmw++, 0xFFFF);
    put_vm_word(vmw++, static_cast<std::uint16_t>(StartupVmOpcode::WaitTicks));
    put_vm_word(vmw++, 12);
    put_vm_word(vmw++, static_cast<std::uint16_t>(StartupVmOpcode::FillPalette));
    put_vm_word(vmw++, 0x001F);
    put_vm_word(vmw++, StartupVmEndWord);

    const care::rom::WordView startup_vm_rom{startup_vm_bytes};
    const auto startup_vm = decode_startup_vm_script(startup_vm_rom, 0);
    assert(startup_vm.ok());
    assert(startup_vm.instructions.size() == 6);
    const auto& palette_load =
        std::get<StartupVmLoadPalette>(startup_vm.instructions[0].payload);
    assert(palette_load.palette_id == 7);
    assert(palette_load.transparent_entry_indices.size() == 2);
    assert(palette_load.transparent_entry_indices[0] == 2);
    assert(palette_load.transparent_entry_indices[1] == 9);
    const auto& page1 =
        std::get<StartupVmConfigurePage>(startup_vm.instructions[2].payload);
    assert(page1.opcode == StartupVmOpcode::ConfigurePage1);
    assert(page1.action == StartupVmPageAction::Disable);
    const auto& wait =
        std::get<StartupVmWaitTicks>(startup_vm.instructions[3].payload);
    assert(wait.wait.duration_ticks == 12);
    const auto& fill =
        std::get<StartupVmFillPalette>(startup_vm.instructions[4].payload);
    assert(fill.fill.color_word == 0x001F);
    assert(std::holds_alternative<StartupVmEnd>(
        startup_vm.instructions.back().payload
    ));

    std::array<std::uint8_t, 8> unresolved_vm_bytes{};
    unresolved_vm_bytes[0] = static_cast<std::uint8_t>(
        static_cast<std::uint16_t>(StartupVmOpcode::ResourceObjectList)
    );
    const care::rom::WordView unresolved_vm_rom{unresolved_vm_bytes};
    const auto unresolved_vm = decode_startup_vm_script(unresolved_vm_rom, 0);
    assert(unresolved_vm.error == StartupVmDecodeError::UnresolvedOperandContract);
    assert(unresolved_vm.error_word == 0);
    assert(unresolved_vm.raw_opcode
        == static_cast<std::uint16_t>(StartupVmOpcode::ResourceObjectList));

    PersistentState state{0x00F8};
    assert(state.all_adventure_activities_complete());
    assert(!state.continue_available());

    constexpr std::array<std::uint8_t, 8> ima_payload{
        0x10, 0x32, 0x54, 0x76, 0x98, 0xBA, 0xDC, 0xFE,
    };
    constexpr std::array<std::int16_t, 16> expected_pcm{
        0, 1, 4, 8, 15, 27, 47, 88,
        82, 66, 41, 10, -28, -84, -181, -380,
    };
    const auto pcm = decode_voice_ima(ima_payload);
    assert(pcm.size() == expected_pcm.size());
    for (std::size_t i = 0; i < expected_pcm.size(); ++i) {
        assert(pcm[i] == expected_pcm[i]);
    }

    std::array<std::uint8_t, SunplusInstrumentHeaderSize> instrument_object{};
    for (std::size_t i = 0; i < SunplusInstrumentSignature.size(); ++i) {
        instrument_object[i] = SunplusInstrumentSignature[i];
    }
    const auto put_instrument_u32 =
        [&instrument_object](std::size_t offset, std::uint32_t value) {
            instrument_object[offset + 0U] = static_cast<std::uint8_t>(value);
            instrument_object[offset + 1U] = static_cast<std::uint8_t>(value >> 8U);
            instrument_object[offset + 2U] = static_cast<std::uint8_t>(value >> 16U);
            instrument_object[offset + 3U] = static_cast<std::uint8_t>(value >> 24U);
        };
    put_instrument_u32(0x10, 22'050);
    put_instrument_u32(0x14, 0x1234);
    put_instrument_u32(0x18, 0x11111111);
    put_instrument_u32(0x1C, 0x22222222);
    put_instrument_u32(0x20, 0x33333333);
    put_instrument_u32(0x24, 0x44444444);

    const auto instrument_header =
        parse_sunplus_instrument_header(instrument_object);
    assert(instrument_header.has_value());
    assert(instrument_header->sample_rate == 22'050);
    assert(instrument_header->declared_size == 0x1234);
    assert(instrument_header->field_u1 == 0x11111111);
    assert(instrument_header->field_u2 == 0x22222222);
    assert(instrument_header->field_u3 == 0x33333333);
    assert(instrument_header->field_u4 == 0x44444444);

    auto bad_instrument = instrument_object;
    bad_instrument[0] = 'X';
    assert(!parse_sunplus_instrument_header(bad_instrument).has_value());

    constexpr std::array<std::uint8_t, 8> mixed_instrument_table{
        0x20, 0x00, 0x34, 0x12, // far pointer: 0x0020:0x1234
        0xFF, 0xFF,             // raw metadata word
        0x07, 0x00,             // raw metadata word
    };
    std::vector<std::uint8_t> synthetic_instrument_high(
        (InstrumentObjectCount + ToneMakerObjectCount) * 32U
    );
    std::vector<InstrumentTableEntry> synthetic_instrument_entries;
    synthetic_instrument_entries.reserve(
        InstrumentObjectCount + ToneMakerObjectCount
    );

    for (std::uint16_t i = 0; i < InstrumentObjectCount; ++i) {
        const auto high_offset = static_cast<std::size_t>(i) * 32U;
        for (std::size_t j = 0; j < SunplusInstrumentSignature.size(); ++j) {
            synthetic_instrument_high[high_offset + j] =
                SunplusInstrumentSignature[j];
        }
        synthetic_instrument_entries.emplace_back(InstrumentFarPointerEntry{
            .low_byte_offset = i * 4U,
            .segment = 0x20,
            .offset_word = i,
            .pointer_word = static_cast<std::uint32_t>(0x200000U + i),
            .high_offset = high_offset,
        });
    }

    const auto tone_offset =
        static_cast<std::size_t>(InstrumentObjectCount) * 32U;
    for (std::size_t j = 0; j < ToneMakerSignature.size(); ++j) {
        synthetic_instrument_high[tone_offset + j] = ToneMakerSignature[j];
    }
    synthetic_instrument_entries.emplace_back(InstrumentFarPointerEntry{
        .low_byte_offset = InstrumentObjectCount * 4U,
        .segment = 0x20,
        .offset_word = InstrumentObjectCount,
        .pointer_word = static_cast<std::uint32_t>(
            0x200000U + InstrumentObjectCount
        ),
        .high_offset = tone_offset,
    });

    const auto resolved_instruments = resolve_instrument_pointer_entries(
        synthetic_instrument_entries,
        synthetic_instrument_high
    );
    const auto instrument_closure =
        instrument_bank_closure(resolved_instruments);
    assert(instrument_closure.pointer_entries == 36);
    assert(instrument_closure.instruments == 35);
    assert(instrument_closure.tone_makers == 1);
    assert(instrument_closure.unknown == 0);
    assert(instrument_closure.unique_target_offsets == 36);
    assert(instrument_closure.matches_retail_census());
    assert(validate_retail_instrument_bank(
        synthetic_instrument_entries,
        synthetic_instrument_high
    ));

    auto duplicate_instrument_entries = synthetic_instrument_entries;
    std::get<InstrumentFarPointerEntry>(duplicate_instrument_entries.back())
        .high_offset = 0;
    assert(!validate_retail_instrument_bank(
        duplicate_instrument_entries,
        synthetic_instrument_high
    ));

    const auto parsed_instrument_table =
        parse_instrument_pointer_table(mixed_instrument_table, 0, mixed_instrument_table.size());
    assert(parsed_instrument_table.has_value());
    assert(parsed_instrument_table->size() == 3);
    const auto& instrument_pointer =
        std::get<InstrumentFarPointerEntry>((*parsed_instrument_table)[0]);
    assert(instrument_pointer.segment == 0x0020);
    assert(instrument_pointer.offset_word == 0x1234);
    assert(instrument_pointer.pointer_word == 0x00201234);
    assert(instrument_pointer.high_offset == 0x2468);
    assert(std::get<InstrumentMetadataWord>((*parsed_instrument_table)[1]).value == 0xFFFF);
    assert(std::get<InstrumentMetadataWord>((*parsed_instrument_table)[2]).value == 7);

    std::array<std::uint8_t, 42> voice_object{};
    for (std::size_t i = 0; i < SunplusVoiceSignature.size(); ++i) {
        voice_object[i] = SunplusVoiceSignature[i];
    }
    const auto put_le_u32 = [&voice_object](std::size_t offset, std::uint32_t value) {
        voice_object[offset + 0] = static_cast<std::uint8_t>(value);
        voice_object[offset + 1] = static_cast<std::uint8_t>(value >> 8U);
        voice_object[offset + 2] = static_cast<std::uint8_t>(value >> 16U);
        voice_object[offset + 3] = static_cast<std::uint8_t>(value >> 24U);
    };
    put_le_u32(0x10, VoiceSampleRateHz);
    put_le_u32(0x14, 2);
    put_le_u32(0x18, 21); // 42 physical bytes
    put_le_u32(0x1C, 21);
    voice_object[0x28] = 0x11;
    voice_object[0x29] = 0x70;

    const auto voice_header = parse_sunplus_voice_header(voice_object);
    assert(voice_header.has_value());
    assert(voice_header->sample_rate == VoiceSampleRateHz);
    const auto voice_payload = sunplus_voice_payload(voice_object, *voice_header);
    assert(voice_payload.size() == 2);
    assert(voice_payload[0] == 0x11 && voice_payload[1] == 0x70);

    voice_object[0x1C] = 20; // break mirrored size invariant
    assert(!parse_sunplus_voice_header(voice_object).has_value());

    std::array<std::uint16_t, care::graphics::FullPaletteWords> palette{};
    care::graphics::fill_palette(palette, 0x1234);
    assert(palette.front() == 0x1234 && palette.back() == 0x1234);
    care::graphics::palette_write_entry(palette, 7, 0x4567);
    assert(palette[7] == 0x4567);
    care::graphics::mark_palette_entry_transparent(palette, 7);
    assert(palette[7] == 0xC567);

    constexpr std::array<std::uint8_t, 1> packed2{0x1B};
    const auto indices2 = care::graphics::read_packed_indices(packed2, 0, 4, 2);
    assert(indices2.has_value());
    assert((*indices2)[0] == 0 && (*indices2)[1] == 1
        && (*indices2)[2] == 2 && (*indices2)[3] == 3);

    constexpr std::array<std::uint8_t, 2> packed4{0x12, 0xAB};
    const auto indices4 = care::graphics::read_packed_indices(packed4, 0, 4, 4);
    assert(indices4.has_value());
    assert((*indices4)[0] == 1 && (*indices4)[1] == 2
        && (*indices4)[2] == 10 && (*indices4)[3] == 11);

    constexpr std::array<std::uint8_t, 3> packed6{0x04, 0x2F, 0xC0};
    const auto indices6 = care::graphics::read_packed_indices(packed6, 0, 4, 6);
    assert(indices6.has_value());
    assert((*indices6)[0] == 1 && (*indices6)[1] == 2
        && (*indices6)[2] == 63 && (*indices6)[3] == 0);

    constexpr std::array<std::uint8_t, 3> packed8{7, 42, 255};
    const auto indices8 = care::graphics::read_packed_indices(packed8, 0, 3, 8);
    assert(indices8.has_value());
    assert((*indices8)[0] == 7 && (*indices8)[1] == 42 && (*indices8)[2] == 255);

    std::array<std::uint16_t, care::graphics::FullPaletteWords> indexed_palette{};
    indexed_palette[33] = 0x7C00;
    indexed_palette[34] = 0x03E0;
    indexed_palette[42] = 0x001F;
    indexed_palette[43] = 0xFFFF;

    const auto colored4 = care::graphics::decode_spg_indexed_samples(
        packed4,
        0,
        4,
        0x0201, // 4-bpp, palette base 32
        indexed_palette
    );
    assert(colored4.has_value());
    assert(colored4->size() == 4);
    assert((*colored4)[0].pixel_index == 1);
    assert((*colored4)[0].palette_index == 33);
    assert(((*colored4)[0].color.rgb == care::graphics::Rgb8{255, 0, 0}));
    assert((*colored4)[1].palette_index == 34);
    assert(((*colored4)[1].color.rgb == care::graphics::Rgb8{0, 255, 0}));
    assert((*colored4)[2].palette_index == 42);
    assert(((*colored4)[2].color.rgb == care::graphics::Rgb8{0, 0, 255}));
    assert((*colored4)[3].palette_index == 43);
    assert((*colored4)[3].color.transparent);

    {
        auto line = care::graphics::new_spg_line_buffer();
        constexpr std::array<std::uint16_t, 3> row{
            0x7C00,
            0x8000,
            0x001F,
        };
        care::graphics::composite_spg_row(
            line, row, 0, false, false, 0
        );
        assert(line[0] == 0x7C00);
        assert(line[1] == 0x8000);
        assert(line[2] == 0x001F);

        auto flipped = care::graphics::new_spg_line_buffer();
        care::graphics::composite_spg_row(
            flipped, row, 0, true, false, 0
        );
        assert(flipped[0] == 0x001F);
        assert(flipped[1] == 0x8000);
        assert(flipped[2] == 0x7C00);

        auto wrapped = care::graphics::new_spg_line_buffer();
        constexpr std::array<std::uint16_t, 2> wrap_row{
            0x7C00,
            0x03E0,
        };
        care::graphics::composite_spg_row(
            wrapped, wrap_row, -1, false, false, 0
        );
        assert(wrapped[0] == 0x03E0);
        assert(wrapped[319] == 0x8000);

        auto blended = care::graphics::new_spg_line_buffer();
        blended[0] = 0x001F;
        constexpr std::array<std::uint16_t, 1> red{0x7C00};
        care::graphics::composite_spg_row(
            blended, red, 0, false, true, 1
        );
        assert(blended[0] == 0x3C0F);
    }

    constexpr std::array<std::uint16_t, 8> sprite_words{
        5, 10, 20, 0x7031,
        0, 0, 0, 0,
    };
    const auto sprite0 = care::graphics::read_spg_sprite_entry(sprite_words, 0);
    assert(sprite0.has_value());
    assert(sprite0->tile == 5);
    assert(sprite0->raw_x == 10);
    assert(sprite0->raw_y == 20);
    assert(sprite0->priority() == 3);
    assert(sprite0->bits_per_pixel() == 4);
    assert(sprite0->width() == 64);
    assert(sprite0->blended());
    assert(!care::graphics::read_spg_sprite_entry(sprite_words, 2).has_value());

    std::array<std::uint8_t, 4000> synthetic_low_rom{};
    const auto put_word = [&synthetic_low_rom](
        std::size_t word_address,
        std::uint16_t value
    ) {
        const auto byte_offset = word_address * 2U;
        synthetic_low_rom[byte_offset + 0U] = static_cast<std::uint8_t>(value);
        synthetic_low_rom[byte_offset + 1U] = static_cast<std::uint8_t>(value >> 8U);
    };

    const care::rom::WordView rom_view{synthetic_low_rom};
    assert(rom_view.word_count() == 2000);

    // Synthetic retail class descriptor with one explicit null event slot.
    put_word(1200, 10);    // instance words
    put_word(1201, 3);     // handler count
    put_word(1202, 1300);  // constructor far-pointer slot
    put_word(1203, 1302);  // destructor far-pointer slot
    put_word(1204, 0x201A);
    put_word(1205, 1304);
    put_word(1206, 0x0000);
    put_word(1207, 0x0000);
    put_word(1208, 0x2101);
    put_word(1209, 1306);

    put_word(1300, 0);
    put_word(1301, 1500);
    put_word(1302, 0);
    put_word(1303, 1510);
    put_word(1304, 0);
    put_word(1305, 1520);
    put_word(1306, 0);
    put_word(1307, 1530);

    const auto synthetic_class = parse_class_descriptor(
        rom_view,
        1200,
        1300,
        1400,
        1500,
        1600
    );
    assert(synthetic_class.has_value());
    assert(synthetic_class->instance_words == 10);
    assert(synthetic_class->constructor_target_word == 1500);
    assert(synthetic_class->destructor_target_word == 1510);
    assert(synthetic_class->handlers.size() == 3);
    assert(synthetic_class->handlers[0].event_id == 0x201A);
    assert(synthetic_class->handlers[0].target_word == 1520);
    assert(synthetic_class->handlers[1].is_null);
    assert(!synthetic_class->handlers[1].target_word.has_value());
    assert(synthetic_class->handlers[2].event_id == 0x2101);
    assert(synthetic_class->handlers[2].target_word == 1530);
    const auto* enter_handler = find_event_handler(*synthetic_class, 0x201A);
    assert(enter_handler != nullptr);
    assert(enter_handler->target_word == 1520);
    assert(find_event_handler(*synthetic_class, 0x9999) == nullptr);

    auto synthetic_menu_class = *synthetic_class;
    synthetic_menu_class.descriptor_word = B4D4MenuDescriptorWord;
    synthetic_menu_class.handlers.push_back({
        .event_id = to_underlying(EventId::PreUnloadRelease),
        .slot_word = 0,
        .target_word = 1540,
        .is_null = false,
    });
    auto synthetic_selector_class = *synthetic_class;
    synthetic_selector_class.descriptor_word = LearningAdventureSelectorDescriptorWord;
    synthetic_selector_class.handlers.push_back({
        .event_id = to_underlying(EventId::PreUnloadRelease),
        .slot_word = 0,
        .target_word = 1550,
        .is_null = false,
    });

    const auto catalog = make_class_catalog({
        synthetic_menu_class,
        synthetic_selector_class,
    });
    assert(catalog.find(B4D4MenuDescriptorWord) != nullptr);
    assert(catalog.find(LearningAdventureSelectorDescriptorWord) != nullptr);
    assert(catalog.find(0xFFFF) == nullptr);

    static_assert(ObjectCreateServiceWord == 0x212CC);
    static_assert(BulkObjectTeardownServiceWord == 0x212BB);
    static_assert(ReleaseOwnedObjectServiceWord == 0x21338);
    static_assert(owned_object_release_request(ObjectHandle{0}).handle == ObjectHandle{0});
    static_assert(owned_object_release_request(ObjectHandle{9}).handle == ObjectHandle{9});
    static_assert(owned_object_release_request(ObjectHandle{9}).service_word == 0x21338);

    const auto created_menu = object_create_result_contract(
        catalog,
        ObjectCreateRequest{
            .descriptor_word = B4D4MenuDescriptorWord,
            .constructor_arg0 = 0,
            .constructor_arg1 = 500,
        },
        ObjectHandle{7}
    );
    assert(created_menu.has_value());
    assert(created_menu->handle == ObjectHandle{7});
    assert(created_menu->descriptor_word == B4D4MenuDescriptorWord);
    assert(created_menu->instance_words == 10);
    assert(created_menu->constructor_target_word == 1500);
    const auto opaque_zero_handle = object_create_result_contract(
        catalog,
        ObjectCreateRequest{.descriptor_word = B4D4MenuDescriptorWord},
        ObjectHandle{0}
    );
    assert(opaque_zero_handle.has_value());
    assert(opaque_zero_handle->handle == ObjectHandle{0});

    const auto menu_object_plan =
        object_construction_plan(catalog, B4D4MenuDescriptorWord);
    assert(menu_object_plan.has_value());
    assert(menu_object_plan->instance_words == 10);
    assert(menu_object_plan->constructor_target_word == 1500);
    assert(menu_object_plan->destructor_target_word == 1510);

    const auto menu_enter_dispatch =
        event_dispatch_plan(catalog, B4D4MenuDescriptorWord, 0x201A);
    assert(menu_enter_dispatch.has_value());
    assert(menu_enter_dispatch->handler_target_word == 1520);
    assert(!event_dispatch_plan(catalog, B4D4MenuDescriptorWord, 0x9999).has_value());

    constexpr std::array<std::uint16_t, 3> active_descriptors{
        B4D4MenuDescriptorWord,
        LearningAdventureSelectorDescriptorWord,
        B4D4MenuDescriptorWord,
    };
    assert(SharedEventDispatcherWord == 0x1C278);
    static_assert(RetailEventFrameWordCount == 7);
    static_assert(RetailEventPayloadWordCount == 4);
    constexpr auto transition_frame = retail_event_frame(
        to_underlying(EventId::RequestModeTransition),
        {0x2209, 0x220A},
        {
            static_cast<std::uint16_t>(ModeId::FriendMatching),
            0x0804,
            0,
            0,
        }
    );
    constexpr auto transition_frame_words = transition_frame.words();
    static_assert(transition_frame_words[0] == 0x2003);
    static_assert(transition_frame_words[1] == 0x2209);
    static_assert(transition_frame_words[2] == 0x220A);
    static_assert(transition_frame_words[3]
        == static_cast<std::uint16_t>(ModeId::FriendMatching));
    static_assert(transition_frame_words[4] == 0x0804);
    static_assert(transition_frame_words[5] == 0);
    static_assert(transition_frame_words[6] == 0);

    const auto lifecycle_broadcast = event_broadcast(EventId::ModeEnter);
    assert(lifecycle_broadcast.event_id == 0x201A);
    assert(lifecycle_broadcast.payload_words.empty());

    constexpr std::array<std::uint16_t, 2> raw_2034_payload{0x0431, 5};
    const auto raw_broadcast = event_broadcast_raw(
        TargetedResourceCommandEvent2034,
        raw_2034_payload
    );
    assert(raw_broadcast.event_id == 0x2034);
    assert(raw_broadcast.payload_words.size() == 2);
    assert(raw_broadcast.payload_words[0] == 0x0431);
    assert(raw_broadcast.payload_words[1] == 5);

    const auto planned_mode_enter = plan_event_broadcast(
        catalog,
        active_descriptors,
        lifecycle_broadcast
    );
    assert(planned_mode_enter.size() == 3);
    assert(planned_mode_enter[0].handler_target_word == 1520);

    const auto enter_broadcast = broadcast_event_plans(
        catalog, active_descriptors, 0x201A
    );
    assert(enter_broadcast.size() == 3);
    assert(enter_broadcast[0].handler_target_word == 1520);
    assert(enter_broadcast[1].descriptor_word == LearningAdventureSelectorDescriptorWord);

    const auto allocated_menu =
        allocate_instance_storage(catalog, B4D4MenuDescriptorWord);
    assert(allocated_menu.has_value());
    assert(allocated_menu->words.size() == 10);
    assert(allocated_menu->descriptor_word == B4D4MenuDescriptorWord);

    // Synthetic 39 x 10-word registry with exact public mode-ID domain.
    for (std::size_t index = 0; index < ModeCount; ++index) {
        const auto p = index * ModeRecordWords;
        put_word(p + 0U, static_cast<std::uint16_t>(index));
        put_word(p + 1U, 0);
        put_word(p + 2U, static_cast<std::uint16_t>(index == 0 ? 400 : 0));
        put_word(p + 3U, 0);
        put_word(p + 4U, 0);
        put_word(p + 5U, static_cast<std::uint16_t>(0x8000U + index));
        put_word(p + 6U, 0x0028);
        put_word(p + 7U, 0);
        put_word(p + 8U, 0);
        put_word(p + 9U, 0xFFFF);
    }

    // One B4D4 spawn whose constructor argument points at a two-choice menu.
    put_word(400, B4D4MenuDescriptorWord);
    put_word(401, 0);
    put_word(402, 500);
    put_word(403, 0); // spawn-list terminator

    put_word(500, 0x8003); // style/state
    put_word(501, 0x2031); // help/instruction event
    put_word(502, 0x001A); // Learning Zone shortcut
    put_word(503, 0x001D); // Exit/back
    put_word(504, 2);      // choices

    put_word(505, 1);
    put_word(506, 2);
    put_word(507, 3);
    put_word(508, 4);
    put_word(509, 0);
    put_word(510, 600);

    put_word(511, 5);
    put_word(512, 6);
    put_word(513, 7);
    put_word(514, 8);
    put_word(515, 0);
    put_word(516, 610);

    put_word(600, 1);
    put_word(601, 0x0012); // deterministic Alphabet Adventure target
    put_word(610, 0);      // mode-specific special handling

    assert(care::rom::far_word_address(2, 0xC9B4) == 0x2C9B4);

    const auto registry = parse_mode_registry(rom_view, 0);
    assert(registry.has_value());
    assert(registry->records.size() == ModeCount);
    assert(registry->records[0].mode == ModeId::StartupTransition);
    assert(registry->records[38].mode == ModeId::RatingCategory3);

    const auto spawns = parse_spawn_list(rom_view, 400);
    assert(spawns.ok());
    assert(spawns.records.size() == 1);
    assert(spawns.records[0].descriptor_word == B4D4MenuDescriptorWord);
    assert(spawns.records[0].arg_far_pointer_candidate == 500);

    const auto menu = parse_b4d4_menu_from_spawn(rom_view, spawns.records[0]);
    assert(menu.has_value());
    assert(menu->style_state == 0x8003);
    assert(menu->help_event == 0x2031);
    assert(menu->learning_zone_target == ModeId::LearningZoneDifficulty);
    assert(menu->exit_back_target == ModeId::MainMenu);
    assert(menu->choices.size() == 2);
    assert(menu->choices[0].action.kind == MenuActionKind::RuntimeModeTargets);
    assert(menu->choices[0].action.targets.size() == 1);
    assert(menu->choices[0].action.targets[0] == ModeId::AlphabetAdventure);
    assert(menu->choices[1].action.kind == MenuActionKind::ModeSpecificSpecialHandling);
    assert(menu->choices[1].action.targets.empty());
    assert(menu_exit_target(*menu) == ModeId::MainMenu);
    assert(menu_learning_zone_target(*menu) == ModeId::LearningZoneDifficulty);
    assert(menu_action_target(menu->choices[0].action, 0) == ModeId::AlphabetAdventure);
    assert(menu_action_target(menu->choices[0].action, 99) == ModeId::AlphabetAdventure);
    assert(!menu_action_target(menu->choices[1].action, 0).has_value());

    MenuAction four_targets{
        .pointer_word = 0,
        .kind = MenuActionKind::RuntimeModeTargets,
        .targets = {
            ModeId::ShapeSorterA,
            ModeId::ShapeSorterB,
            ModeId::ShapeSorterC,
            ModeId::ShapeSorterD,
        },
    };
    assert(menu_action_target(four_targets, 0) == ModeId::ShapeSorterA);
    assert(menu_action_target(four_targets, 3) == ModeId::ShapeSorterD);
    assert(menu_action_target(four_targets, 4) == ModeId::ShapeSorterA);
    assert(menu_action_target(four_targets, 9) == ModeId::ShapeSorterB);

    // Synthetic public-mode resource pointer table.
    for (std::size_t mode = 0; mode < ModeCount; ++mode) {
        put_word(700 + mode * 2U, 0);
        put_word(700 + mode * 2U + 1U, static_cast<std::uint16_t>(800 + mode));
    }
    const auto resource_pointers = parse_mode_resource_pointer_table(rom_view, 700);
    assert(resource_pointers.has_value());
    assert(resource_pointers->resource_block_words[0] == 800);
    assert(resource_pointers->resource_block_words[38] == 838);

    // The real registry is not stored in public mode-ID order. Simulate that
    // explicitly while keeping each record's original table_index.
    auto shuffled_registry = *registry;
    const auto temp_record = shuffled_registry.records[0];
    shuffled_registry.records[0] = shuffled_registry.records[26];
    shuffled_registry.records[26] = temp_record;

    const auto learning_zone_plan = build_mode_load_plan(
        shuffled_registry,
        *resource_pointers,
        ModeId::LearningZoneDifficulty
    );
    assert(learning_zone_plan.has_value());
    assert(learning_zone_plan->registry_index == 26);
    assert(learning_zone_plan->resource_block_word == 826);

    // Resource block 800 -> object area 1100. Exercise both retail loaders.
    constexpr std::uint32_t resource_block_word = 800;
    constexpr std::uint32_t object_area_word =
        resource_block_word + ModeResourceObjectAreaOffsetWords;
    static_assert(object_area_word == 1100);

    // Optional 0x4443 compact head, count 2.
    put_word(1100, 0x1111);
    put_word(1101, 0x0022);
    put_word(1102, 2);
    put_word(1103, B4D4MenuDescriptorWord);
    put_word(1104, ResourceObjectMarker4443);

    put_word(1105, 0x0100); // resource/object type
    put_word(1106, 12);     // x
    put_word(1107, 34);     // y
    put_word(1108, 5);      // config/state
    put_word(1109, 0x9999); // unresolved field4
    put_word(1110, B4D4MenuDescriptorWord);
    put_word(1111, ResourceObjectMarker4443);
    put_word(1112, 0xAAAA);
    put_word(1113, 0xBBBB);

    // Mandatory 0x4643 section, first record embeds count 2 in field3.
    put_word(1114, 0x0200);
    put_word(1115, 1);
    put_word(1116, 2);
    put_word(1117, 2);
    put_word(1118, 0x1234);
    put_word(1119, B4D4MenuDescriptorWord);
    put_word(1120, ResourceObjectMarker4643);

    put_word(1121, 0x0201);
    put_word(1122, 3);
    put_word(1123, 4);
    put_word(1124, 9);
    put_word(1125, 0x5678);
    put_word(1126, LearningAdventureSelectorDescriptorWord);
    put_word(1127, ResourceObjectMarker4643);

    // Seven-word zero-class terminator; only fields +5/+6 are required zero.
    for (std::size_t i = 0; i < SerializedObjectRecordWords; ++i) {
        put_word(1128 + i, 0);
    }

    constexpr std::array<std::uint16_t, 2> known_resource_descriptors{
        B4D4MenuDescriptorWord,
        LearningAdventureSelectorDescriptorWord,
    };
    const auto resources = parse_mode_resource_objects(
        rom_view, resource_block_word, known_resource_descriptors
    );
    assert(resources.has_value());
    assert(resources->section_4443.has_value());
    assert(resources->section_4443->count == 2);
    assert(resources->section_4443->regular_records.size() == 1);
    assert(resources->section_4443->regular_records[0].resource_type_id == 0x0100);
    assert(resources->section_4443->regular_records[0].x == 12);
    assert(resources->section_4443->regular_records[0].y == 34);
    assert(resources->section_4443->trailer_words[0] == 0xAAAA);
    assert(resources->section_4643.count == 2);
    assert(resources->section_4643.records.size() == 2);
    assert(resources->section_4643.records[1].descriptor_word
        == LearningAdventureSelectorDescriptorWord);
    assert(resources->section_4643.terminator_word == 1128);

    const auto mode_manifest =
        build_mode_object_manifest(catalog, spawns, *resources);
    assert(mode_manifest.has_value());
    assert(mode_manifest->top_level_spawns.size() == 1);
    assert(mode_manifest->top_level_spawns[0].object.descriptor_word
        == B4D4MenuDescriptorWord);
    assert(mode_manifest->top_level_spawns[0].constructor_arg0 == 0);
    assert(mode_manifest->top_level_spawns[0].constructor_arg1 == 500);

    assert(mode_manifest->compact_4443_head.has_value());
    assert(mode_manifest->compact_4443_head->raw_field0 == 0x1111);
    assert(mode_manifest->compact_4443_head->raw_field1 == 0x0022);
    assert(mode_manifest->regular_4443.size() == 1);
    assert(mode_manifest->regular_4443[0].resource_type_id == 0x0100);
    assert(mode_manifest->regular_4443[0].field4 == 0x9999);
    assert(mode_manifest->section_4643.size() == 2);
    assert(mode_manifest->section_4643[1].object.descriptor_word
        == LearningAdventureSelectorDescriptorWord);

    const auto active_mode_descriptors = active_descriptor_words(*mode_manifest);
    assert(active_mode_descriptors.size() == 5);
    assert(active_mode_descriptors[0] == B4D4MenuDescriptorWord);
    assert(active_mode_descriptors[4] == LearningAdventureSelectorDescriptorWord);

    auto runtime_objects = materialize_mode_object_set(*mode_manifest);
    assert(runtime_objects.objects.size() == 5);
    assert(runtime_objects.objects[0].slot.ordinal == 0);
    assert(runtime_objects.objects[4].slot.ordinal == 4);
    assert(runtime_objects.objects[0].storage.words.size() == 10);
    assert(runtime_objects.objects[4].storage.words.size() == 10);
    assert(!runtime_objects.objects[0].retail_handle.has_value());

    const auto& runtime_spawn_source =
        std::get<SpawnObjectSourceData>(runtime_objects.objects[0].source);
    assert(runtime_spawn_source.constructor_arg0 == 0);
    assert(runtime_spawn_source.constructor_arg1 == 500);

    const auto& runtime_compact_source =
        std::get<CompactResourceSourceData>(runtime_objects.objects[1].source);
    assert(runtime_compact_source.raw_field0 == 0x1111);
    assert(runtime_compact_source.raw_field1 == 0x0022);

    const auto& runtime_resource_source =
        std::get<ResourceObjectSourceData>(runtime_objects.objects[2].source);
    assert(runtime_resource_source.resource_type_id == 0x0100);
    assert(runtime_resource_source.x == 12);
    assert(runtime_resource_source.y == 34);
    assert(runtime_resource_source.field4 == 0x9999);

    assert(assign_retail_handle(runtime_objects, 0, ObjectHandle{0}));
    assert(runtime_objects.objects[0].retail_handle == ObjectHandle{0});
    assert(assign_retail_handle(runtime_objects, 4, ObjectHandle{0x1234}));
    assert(runtime_objects.objects[4].retail_handle == ObjectHandle{0x1234});
    assert(!assign_retail_handle(runtime_objects, 5, ObjectHandle{1}));

    const auto runtime_enter = runtime_object_event_plan(
        catalog,
        runtime_objects.objects[4],
        to_underlying(EventId::ModeEnter)
    );
    assert(runtime_enter.has_value());
    assert(runtime_enter->object.ordinal == 4);
    assert(runtime_enter->dispatch.handler_target_word == 1520);

    const auto object_slots = mode_object_slots(*mode_manifest);
    assert(object_slots.size() == 5);
    assert(object_slots[0].ordinal == 0);
    assert(object_slots[0].source_kind == ModeObjectSourceKind::TopLevelSpawn);
    assert(object_slots[1].source_kind == ModeObjectSourceKind::Compact4443Head);
    assert(object_slots[2].source_kind == ModeObjectSourceKind::Regular4443);
    assert(object_slots[3].source_kind == ModeObjectSourceKind::Section4643);
    assert(object_slots[4].source_kind == ModeObjectSourceKind::Section4643);
    assert(object_slots[4].source_index == 1);

    const auto object_enter_plans = broadcast_event_object_plans(
        catalog,
        *mode_manifest,
        to_underlying(EventId::ModeEnter)
    );
    assert(object_enter_plans.size() == 5);
    assert(object_enter_plans[0].object.ordinal == 0);
    assert(object_enter_plans[4].object.ordinal == 4);
    assert(object_enter_plans[4].object.descriptor_word
        == LearningAdventureSelectorDescriptorWord);
    assert(object_enter_plans[4].dispatch.handler_target_word == 1520);

    const auto lifecycle = build_mode_object_lifecycle_plan(catalog, *mode_manifest);
    assert(lifecycle.mode_enter.size() == 5);
    assert(lifecycle.pre_unload_release.size() == 5);
    assert(lifecycle.mode_enter[0].handler_target_word == 1520);
    assert(lifecycle.pre_unload_release[0].handler_target_word == 1540);
    assert(lifecycle.pre_unload_release.back().handler_target_word == 1550);

    const auto instance_destruction =
        bulk_instance_destruction_plans(catalog, *mode_manifest);
    assert(instance_destruction.size() == 5);
    assert(instance_destruction[0].object.ordinal == 0);
    assert(instance_destruction[4].object.ordinal == 4);
    assert(instance_destruction[4].object.source_index == 1);
    assert(instance_destruction[4].destructor_target_word == 1510);

    const auto destruction = bulk_destruction_plans(catalog, *mode_manifest);
    assert(destruction.size() == 5);
    assert(destruction[0].destructor_target_word == 1510);
    assert(destruction.back().descriptor_word == LearningAdventureSelectorDescriptorWord);

    const auto full_mode_plan = build_mode_runtime_plan(
        rom_view,
        *registry,
        *resource_pointers,
        catalog,
        ModeId::StartupTransition
    );
    assert(full_mode_plan.has_value());
    assert(full_mode_plan->load.primary_spawn_list_word == 400);
    assert(full_mode_plan->load.resource_block_word == 800);
    assert(full_mode_plan->top_level_spawns.records.size() == 1);
    assert(full_mode_plan->objects.top_level_spawns.size() == 1);
    assert(full_mode_plan->objects.compact_4443_head.has_value());
    assert(full_mode_plan->objects.section_4643.size() == 2);

    const auto transition_plan = build_runtime_transition_plan(
        rom_view,
        *registry,
        *resource_pointers,
        catalog,
        *mode_manifest,
        ModeTransitionRequest{ModeId::StartupTransition, 0x0804}
    );
    assert(transition_plan.has_value());
    assert(transition_plan->request.target == ModeId::StartupTransition);
    assert(transition_plan->request_mode_transition_handler_word == 0x24D59);
    assert(transition_plan->old_mode_pre_unload.size() == 5);
    assert(transition_plan->old_mode_destruction.size() == 5);
    assert(transition_plan->old_mode_pre_unload_instances.size() == 5);
    assert(transition_plan->old_mode_destruction_instances.size() == 5);
    assert(transition_plan->old_mode_pre_unload_instances.front().object.ordinal == 0);
    assert(transition_plan->old_mode_pre_unload_instances.back().object.ordinal == 4);
    assert(transition_plan->old_mode_destruction_instances.back().object.ordinal == 4);
    assert(transition_plan->mode_objects_unloaded_handler_word == 0x24DC9);
    assert(transition_plan->new_mode.load.resource_block_word == 800);
    assert(transition_plan->mode_resources_loaded_handler_word == 0x25005);
    assert(transition_plan->new_mode.objects.top_level_spawns.size() == 1);
    assert(transition_plan->new_mode_enter.size() == 5);
    assert(transition_plan->new_mode_enter_instances.size() == 5);
    assert(transition_plan->new_mode_enter_instances.front().object.ordinal == 0);
    assert(transition_plan->new_mode_enter_instances.back().object.ordinal == 4);

    ModeObjectConstructionManifest shape_manifest{};
    shape_manifest.top_level_spawns.push_back(SpawnObjectConstructionPlan{
        .object = ObjectConstructionPlan{
            .descriptor_word = ShapeSorterCompanionDescriptorWord,
            .instance_words = 8,
            .constructor_target_word = 0x20000,
            .destructor_target_word = 0x20010,
        },
        .constructor_arg0 = ShapeSorterCompanionArg0,
        .constructor_arg1 = ShapeSorterCompanionArg1,
    });
    for (std::uint16_t i = 0; i < ShapeSorterFallingObjectCount; ++i) {
        shape_manifest.top_level_spawns.push_back(SpawnObjectConstructionPlan{
            .object = ObjectConstructionPlan{
                .descriptor_word = ShapeSorterFallingDescriptorWord,
                .instance_words = 8,
                .constructor_target_word = 0x27DE7,
                .destructor_target_word = 0x27E29,
            },
            .constructor_arg0 = i,
            .constructor_arg1 = 0,
        });
    }

    const auto shape_view = shape_sorter_spawn_view(
        ModeId::ShapeSorterB,
        shape_manifest
    );
    assert(shape_view.has_value());
    assert(shape_view->mode == ModeId::ShapeSorterB);
    assert(shape_view->companion.constructor_arg0 == 0x0101);
    assert(shape_view->companion.constructor_arg1 == 0);
    assert(shape_view->falling[0].constructor_arg0 == 0);
    assert(shape_view->falling[1].constructor_arg0 == 1);
    assert(shape_view->falling[2].constructor_arg0 == 2);
    assert(shape_view->falling[3].constructor_arg0 == 3);
    assert(shape_view->falling[3].constructor_arg1 == 0);
    assert(shape_sorter_manifest_matches_retail_topology(
        ModeId::ShapeSorterB,
        shape_manifest
    ));
    assert(!shape_sorter_manifest_matches_retail_topology(
        ModeId::ColorChampion,
        shape_manifest
    ));

    auto incomplete_shape_manifest = shape_manifest;
    incomplete_shape_manifest.top_level_spawns.pop_back();
    assert(!shape_sorter_manifest_matches_retail_topology(
        ModeId::ShapeSorterA,
        incomplete_shape_manifest
    ));

    // Synthetic whole voice bank: 298 exact 42-byte SunplusTech.02 objects.
    constexpr std::size_t synthetic_sequence_prefix_bytes = 54;
    constexpr std::size_t synthetic_voice_object_bytes = 42;
    std::array<
        std::uint8_t,
        synthetic_sequence_prefix_bytes + VoiceSfxCount * synthetic_voice_object_bytes
    > synthetic_audio_high{};

    std::array<std::uint8_t, SequenceVoicePointerCount * 4U> full_pointer_bytes{};
    const auto write_pointer = [&full_pointer_bytes](std::size_t index, std::uint32_t value) {
        full_pointer_bytes[index * 4U + 0U] = static_cast<std::uint8_t>(value);
        full_pointer_bytes[index * 4U + 1U] = static_cast<std::uint8_t>(value >> 8U);
        full_pointer_bytes[index * 4U + 2U] = static_cast<std::uint8_t>(value >> 16U);
        full_pointer_bytes[index * 4U + 3U] = static_cast<std::uint8_t>(value >> 24U);
    };
    for (std::size_t i = 0; i <= SequenceCount; ++i) {
        write_pointer(i, HighLogicalWordBase + static_cast<std::uint32_t>(i));
    }
    for (std::size_t voice = 0; voice < VoiceSfxCount; ++voice) {
        const auto table_index = static_cast<std::size_t>(SequenceCount) + voice;
        const auto word_offset = static_cast<std::uint32_t>(
            synthetic_sequence_prefix_bytes / 2U
            + voice * (synthetic_voice_object_bytes / 2U)
        );
        write_pointer(table_index, HighLogicalWordBase + word_offset);

        const auto object_offset =
            synthetic_sequence_prefix_bytes + voice * synthetic_voice_object_bytes;
        for (std::size_t i = 0; i < SunplusVoiceSignature.size(); ++i) {
            synthetic_audio_high[object_offset + i] = SunplusVoiceSignature[i];
        }
        const auto put_object_u32 =
            [&synthetic_audio_high, object_offset](std::size_t field, std::uint32_t value) {
                const auto offset = object_offset + field;
                synthetic_audio_high[offset + 0U] = static_cast<std::uint8_t>(value);
                synthetic_audio_high[offset + 1U] = static_cast<std::uint8_t>(value >> 8U);
                synthetic_audio_high[offset + 2U] = static_cast<std::uint8_t>(value >> 16U);
                synthetic_audio_high[offset + 3U] = static_cast<std::uint8_t>(value >> 24U);
            };
        put_object_u32(0x10, VoiceSampleRateHz);
        put_object_u32(0x14, 2);
        put_object_u32(0x18, 21);
        put_object_u32(0x1C, 21);
    }
    const auto full_pointer_table =
        parse_sequence_voice_pointer_table(full_pointer_bytes, 0);
    assert(full_pointer_table.has_value());
    assert(validate_retail_voice_sfx_bank(synthetic_audio_high, *full_pointer_table));
    const auto last_voice =
        locate_voice_sfx_object(synthetic_audio_high, *full_pointer_table, 297);
    assert(last_voice.has_value());
    assert(last_voice->high_end == synthetic_audio_high.size());

    std::array<std::uint8_t, SequenceVoicePointerCount * 4U> pointer_bytes{};
    for (std::size_t i = 0; i < SequenceVoicePointerCount; ++i) {
        const auto value = HighLogicalWordBase + static_cast<std::uint32_t>(i);
        pointer_bytes[i * 4U + 0U] = static_cast<std::uint8_t>(value);
        pointer_bytes[i * 4U + 1U] = static_cast<std::uint8_t>(value >> 8U);
        pointer_bytes[i * 4U + 2U] = static_cast<std::uint8_t>(value >> 16U);
        pointer_bytes[i * 4U + 3U] = static_cast<std::uint8_t>(value >> 24U);
    }
    const auto pointer_table = parse_sequence_voice_pointer_table(pointer_bytes, 0);
    assert(pointer_table.has_value());
    assert(pointer_table->monotonic());
    assert(high_offset_from_word_address(HighLogicalWordBase) == 0);
    assert(voice_sfx_high_offset(*pointer_table, 0) == 54);

    std::array<std::uint8_t, 650> synthetic_high{};
    synthetic_high[0] = 0x00;
    synthetic_high[1] = 0x20;
    const auto sequence0 = sequence_bytes(synthetic_high, *pointer_table, 0);
    assert(sequence0.has_value());
    const auto hidden_sequence0 = hidden_audio_sequence_from_test_id(
        synthetic_high,
        *pointer_table,
        0x8000
    );
    assert(hidden_sequence0.has_value());
    assert(hidden_sequence0->sequence_index == 0);
    assert(hidden_sequence0->test_id == 0x8000);
    assert(hidden_sequence0->bytes.size() == sequence0->size());
    assert(!hidden_audio_sequence_from_test_id(
        synthetic_high,
        *pointer_table,
        0x801B
    ).has_value());
    assert(sequence0->size() == 2);
    assert((*sequence0)[0] == 0x00 && (*sequence0)[1] == 0x20);

    constexpr std::array<std::uint8_t, 14> synthetic_instrument_table{
        0x01, 0x00,             // metadata word 0x0001
        0x20, 0x00, 0x10, 0x00, // far pointer 0x200010 -> HIGH 0x20
        0xFF, 0xFF,             // metadata word 0xFFFF
        0x20, 0x00, 0x20, 0x00, // far pointer 0x200020 -> HIGH 0x40
        0x02, 0x00,             // metadata word 0x0002
    };
    {
        // One canonical mixed-table parser and pointer-resolution model.
        const auto table = parse_instrument_pointer_table(
            synthetic_instrument_table, 0, synthetic_instrument_table.size());
        assert(table && table->size() == 5);
        assert(std::get<InstrumentMetadataWord>((*table)[0]).value == 1);
        const auto& first = std::get<InstrumentFarPointerEntry>((*table)[1]);
        assert(first.pointer_word == 0x200010 && first.high_offset == 0x20);
        assert(std::get<InstrumentMetadataWord>((*table)[2]).value == 0xFFFF);
        const auto& second = std::get<InstrumentFarPointerEntry>((*table)[3]);
        assert(second.pointer_word == 0x200020 && second.high_offset == 0x40);
        assert(std::get<InstrumentMetadataWord>((*table)[4]).value == 2);
        assert(!parse_instrument_pointer_table(synthetic_instrument_table, 2, 4));

        std::array<std::uint8_t, 0x60> high{};
        std::copy(SunplusInstrumentSignature.begin(), SunplusInstrumentSignature.end(), high.begin()+0x20);
        std::copy(ToneMakerSignature.begin(), ToneMakerSignature.end(), high.begin()+0x40);
        assert(classify_instrument_pointer_target(high, first) == InstrumentPointerKind::Instrument);
        assert(classify_instrument_pointer_target(high, second) == InstrumentPointerKind::ToneMaker);
        const auto resolved = resolve_instrument_pointer_entries(*table, high);
        const auto closure = instrument_bank_closure(resolved);
        assert(closure.pointer_entries == 2 && closure.instruments == 1 && closure.tone_makers == 1);
        assert(closure.unknown == 0 && closure.unique_target_offsets == 2);
        assert(!closure.matches_retail_census());
    }

    constexpr std::array<std::uint8_t, 18> sunmidi_stream{
        0x03, 0x02,             // program: channel 2, program 3
        0x01, 0x10, 0xCD, 0xAB, // structurally valid extended command
        0x01, 0x28,             // tempo
        0x05, 0x40,             // duration 5
        0x23, 0x81,             // family 8, dt 0x12, channel 3
        0x3C, 0xAB,             // note 60, unresolved upper byte 0xAB
        0x64, 0xCD,             // volume 100, unresolved upper byte 0xCD
        0x00, 0x20,             // end marker
    };
    const auto midi = parse_sunmidi(sunmidi_stream);
    assert(midi.ok());
    assert(midi.parsed_bytes == sunmidi_stream.size());
    assert(midi.events.size() == 6);

    const auto& program = std::get<SunMidiProgramChange>(midi.events[0]);
    assert(program.channel == 2 && program.program == 3);

    const auto& extended = std::get<SunMidiPitchOrExtended>(midi.events[1]);
    assert(extended.command_word == 0x1001 && extended.argument_word == 0xABCD);

    const auto& tempo = std::get<SunMidiTempo>(midi.events[2]);
    assert(tempo.raw_word == 0x2801);

    const auto& duration = std::get<SunMidiDuration>(midi.events[3]);
    assert(duration.value == 5);

    const auto& note = std::get<SunMidiNote>(midi.events[4]);
    assert(note.family == 8);
    assert(note.dt == 0x12);
    assert(note.channel == 3);
    assert(note.note == 60);
    assert(note.volume == 100);
    assert(note.note_word_upper == 0xAB);
    assert(note.volume_word_upper == 0xCD);
    assert(std::holds_alternative<SunMidiEnd>(midi.events[5]));

    constexpr std::array<std::uint8_t, 4> bad_sunmidi{
        0x00, 0x20, 0x00, 0x20,
    };
    assert(parse_sunmidi(bad_sunmidi).error == SunMidiParseError::TrailingBytesAfterEnd);

    return 0;
}
