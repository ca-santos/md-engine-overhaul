// meu_json.h: the parser moved to plugins/shared/include/nf_json.h (namespace nf::json); this keeps the old name amph::json for amphibious-ops.
#pragma once
#include "nf_json.h"
namespace amph {
namespace json = ::nf::json;
}
