#pragma once

// Compatibility include for the mixed instrument table. Its canonical
// variant representation and parser live in SunplusInstrumentObject.hpp;
// InstrumentBank.hpp owns target classification and retail census checks.
// Keep one representation so these headers can safely be used together.
#include <care/audio/InstrumentBank.hpp>
