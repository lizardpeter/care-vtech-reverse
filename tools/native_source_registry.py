"""Shared native-source inventory for the Ghidra audit and compiler.

Only definitions, not calls or declarations, establish a source record.
Descriptive symbols are explicitly registered; partial implementations remain
reserved against duplicate generation but are not completed native entries.
"""
from __future__ import annotations
import re
from pathlib import Path

# Explicit source-backed symbols in the named audio modules. Keep this list
# intentionally narrower than the set of functions with address-like suffixes:
# select_slot_01C578, for one, is only a part of 0x01C578.
NAMED = {
    'audio/RetailSamplePlayback.cpp': {
        'start_sample_00A572': '00A572',
        'configure_sample_00A5B6': '00A5B6',
        'allocate_physical_01C578': '01C578',
    },
    'audio/RetailAudioSequences.cpp': {
        'initialize_audio_01C442': '01C442',
        'shutdown_audio_01C496': '01C496',
        'set_voice_volume_01C68A': '01C68A',
        'tick_sequences_025A33': '025A33',
    },
    'audio/RetailVoiceAllocator.cpp': {
        'replace_physical_01C4FD': '01C4FD',
        'hardware_idle_00A77F': '00A77F',
    },
    'audio/RetailPhysicalVoices.cpp': {
        'stop_physical_01C710': '01C710',
        'active_physical_01C774': '01C774',
    },
    'audio/RetailEffectScheduler.cpp': {
        'play_0258EA': '0258EA',
        'active_025B1F': '025B1F',
        'stop_025B3F': '025B3F',
    },
}
PARTIAL = {}
# Header implementations proven whole against the cartridge (the router's
# startup layer, run through the differential harness as batch "startup").
NAMED_HEADERS = {
    'include/care/runtime/RetailRawRegistry.hpp': {
        'reserve_identity_023CC1': '023CC1',
        'find_registry_key_02103D': '02103D',
        'first_event_02111E': '02111E',
        'next_event_0211FF': '0211FF',
    },
    'include/care/runtime/RetailStartupCore.hpp': {
        'fill_01750B': '01750B',
        'clear_queue_01BD3D': '01BD3D',
        'clear_aux_023CAD': '023CAD',
        'reset_registry_020F26': '020F26',
        'reset_records_00DD30': '00DD30',
        'dequeue_01C1FE': '01C1FE',
        'controller_defaults_00AB7D': '00AB7D',
    },
    'include/care/runtime/RetailRootStartup.hpp': {
        'cold_settings_0294D8': '0294D8',
    },
    'include/care/runtime/RetailCameraPosition.hpp': {
        'position_camera_014568': '014568',
    },
}
PARTIAL_HEADERS = {
    'include/care/runtime/RetailSceneTransfer.hpp': {
        'divide_02B93D': '02B93D',
        'apply_resource_geometry_00C021': '00C021',
        'apply_scroll_prefix_00C809': '00C809',
        'copy_far_00BF93': '00BF93',
        'copy_ring_00C982': '00C982',
    },
    'include/care/runtime/RetailMenuNative.hpp': {
        'construct_0186EE': '0186EE',
        'enter_selection_01877B': '01877B',
        'direction_018B5C': '018B5C',
    },
    'include/care/runtime/RetailModeResourcePrefix.hpp': {
        'root_after_settings_024D27': '024D27',
        'read_mode_index': '024EBD',
        'apply_resource_prefix_00C021': '00C021',
    },
    'include/care/runtime/RetailEventStep.hpp': {
        'select_event_0240CA': '0240CA',
    },
    'include/care/runtime/RetailStartupCore.hpp': {
    },
    'include/care/runtime/RetailStartupProgress.hpp': {
        'controller_start_01D785': '01D785',
        'runtime_start_02405D': '02405D',
    },
    'include/care/runtime/RetailStartupTables.hpp': {
        'apply_startup_pairs_0287E3': '0287E3',
        'apply_startup_blocks_0287F0': '0287F0',
    },
    'include/care/runtime/RetailBootProbe.hpp': {
        'probe_02B9A5': '02B9A5',
    },
}
DELEGATES = 'runtime/RetailDelegateBatch.cpp'
PREFIX = (r'(?m)^[ \t]*(?:\[\[nodiscard\]\]\s*)?'
          r'(?:(?:static|inline|constexpr)\s+)*'
          r'[A-Za-z_]\w*(?:::\w+)*\s+')
SUFFIX = r'\s*\([^;{}]*\)\s*(?:noexcept\s*)?\{'
DEFINITION = re.compile(PREFIX + r'fn_([0-9A-Fa-f]{6})' + SUFFIX)

def lifted(cpp_dir: Path) -> set[str]:
    """Addresses of the functions tools/lift generated (src/lifted/table.cpp)."""
    table = cpp_dir / 'src/lifted/table.cpp'
    if not table.is_file():
        return set()
    return set(re.findall(r'^\s*\{0x([0-9A-F]{6}), &fn_', table.read_text(encoding='utf-8'), flags=re.M))


def machine_written(cpp_dir: Path) -> set[str]:
    """Addresses written by hand for the native machine (its table)."""
    source = cpp_dir / 'src/machine/HandWritten.cpp'
    if not source.is_file():
        return set()
    return set(re.findall(r'\{0x([0-9A-F]{6}), \w', source.read_text(encoding='utf-8')))


def inventory(cpp_dir: Path):
    """Return (native, forwarded, partial) maps of address to module names."""
    native, forwarded, partial = {}, {}, {}
    root = cpp_dir / 'src'
    for p in sorted(root.rglob('*.cpp')):
        if p.parent.name in ('lifted', 'machine'):
            continue            # see lifted() and machine_written()
        source = p.read_text(encoding='utf-8')
        # Strip comments before matching declarations. Preserve line starts.
        source = re.sub(r'/\*.*?\*/|//[^\n]*', '', source, flags=re.S)
        name = p.relative_to(root).as_posix()
        bucket = forwarded if name == DELEGATES else native
        for address in DEFINITION.findall(source):
            bucket.setdefault(address.upper(), set()).add(p.stem)
        for table, target in ((NAMED, native), (PARTIAL, partial)):
            for symbol, address in table.get(name, {}).items():
                if re.search(PREFIX + re.escape(symbol) + SUFFIX, source):
                    target.setdefault(address, set()).add(p.stem)
    for name, symbols in NAMED_HEADERS.items():
        p=cpp_dir/name
        if not p.is_file():continue
        source=re.sub(r'/\*.*?\*/|//[^\n]*', '', p.read_text(encoding='utf-8'), flags=re.S)
        for symbol,address in symbols.items():
            if re.search(PREFIX+re.escape(symbol)+SUFFIX,source):
                native.setdefault(address,set()).add(p.stem)
    for name, symbols in PARTIAL_HEADERS.items():
        p=cpp_dir/name
        if not p.is_file():continue
        source=re.sub(r'/\*.*?\*/|//[^\n]*', '', p.read_text(encoding='utf-8'), flags=re.S)
        for symbol,address in symbols.items():
            if re.search(PREFIX+re.escape(symbol)+SUFFIX,source):
                partial.setdefault(address,set()).add(p.stem)
    return native, forwarded, partial
