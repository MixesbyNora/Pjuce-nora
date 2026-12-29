#pragma once

// Stateless curve evaluation apart from its settings: 4:1 with a 6 dB knee unless DC Threshold
// says otherwise (docs/DcThreshold.md). Positive return
// values represent attenuation in dB. This class has no envelope or audio I/O.
class SoftKneeGainComputer
{
public:
    static constexpr float ratio = 4.0f;

    void setThresholdDb (float newThresholdDb) noexcept
    {
        thresholdDb = newThresholdDb;
    }

    void setShape (float newRatio, float newKneeDb) noexcept
    {
        slope = 1.0f - 1.0f / newRatio;
        kneeDb = newKneeDb;
    }

    float getGainReductionDb (float inputLevelDb) const noexcept
    {
        const auto overDb = inputLevelDb - thresholdDb;
        const auto halfKneeDb = kneeDb * 0.5f;

        if (overDb <= -halfKneeDb)
            return 0.0f;

        if (overDb >= halfKneeDb)
            return slope * overDb;

        const auto kneePosition = overDb + halfKneeDb;
        return slope * kneePosition * kneePosition / (2.0f * kneeDb);
    }

private:
    float thresholdDb = 0.0f, slope = 1.0f - 1.0f / ratio, kneeDb = 6.0f;
};
