#pragma once

#include "TransformerVoicing.h"
#include "TubeVoicing.h"
#include "GainTubeVoicing.h"
#include "DetectorVoicing.h"
#include "UnitVoicing.h"
#include "AirVoicing.h"
#include "VoicingState.h"

using TransformerVoicingState = VoicingState<TransformerVoicing::Schema>;
using TubeVoicingState = VoicingState<TubeVoicing::Schema>;
using GainTubeVoicingState = VoicingState<GainTubeVoicing::Schema>;
using DetectorVoicingState = VoicingState<DetectorVoicing::Schema>;
using UnitVoicingState = VoicingState<UnitVoicing::Schema>;
using AirVoicingState = VoicingState<AirVoicing::Schema>;
