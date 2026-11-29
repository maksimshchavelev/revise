// Copyright 2026 Maksim Shchavelev <maksimshchavelev@gmail.com>

#pragma once

#include "AlgorithmSettings.hpp" // for AlgorithmSettings
#include "DialogSettings.hpp"    // for DialogSettings
#include "LicenseSettings.hpp"   // for LicenseSettings
#include "MainSettings.hpp"      // for MainSettings
#include "UpdateSettings.hpp"    // for UpdateSettings

namespace core {

/// @brief Interface for all settings
class ISettings : public AlgorithmSettings,
                  public MainSettings,
                  public DialogSettings,
                  public LicenseSettings,
                  public UpdateSettings {
  public:
    virtual ~ISettings() = default;
};

} // namespace core
