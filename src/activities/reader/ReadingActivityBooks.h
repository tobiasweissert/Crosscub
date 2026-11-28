#pragma once

#include <cstdint>
#include <string>

#include "ReadingStatsUtils.h"

// Counts surviving local EPUB/Markdown/XTC cache records, never just recents.
// Missing/deleted/undated records cannot be reconstructed; UI must disclose this.
struct ReadingActivityBooks {
  uint32_t year = 0;
  uint32_t month = 0;
  bool valid = false;
  bool truncated = false;
  static ReadingActivityBooks load(const ReadingStatsDate& today, const std::string& activeCachePath = "",
                                   bool activeCompleted = false, const ReadingStatsDate& activeFinished = {});
};
