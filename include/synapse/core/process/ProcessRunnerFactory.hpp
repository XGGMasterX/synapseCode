#pragma once

#include "synapse/core/process/IProcessRunner.hpp"

#include <memory>

namespace synapse::core::process {

std::unique_ptr<IProcessRunner> createDefaultProcessRunner();

}
