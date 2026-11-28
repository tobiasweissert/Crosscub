#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "ReadingStatsUtils.h"

struct BookReadingStats;

// A bounded read-only snapshot; recency comes from RecentBooksStore, not dates or durations.
struct RecentReadingStats {
  struct Book {
    std::string path;
    std::string title;
    std::string coverBmpPath;
    uint32_t totalReadingSeconds = 0;
    ReadingStatsDate startDate;
  };
  std::array<Book, 2> books{};
  size_t count = 0;
  std::string activeCachePath;
  bool activeCompleted = false;
  ReadingStatsDate activeFinishedDate;

  static RecentReadingStats load(const std::string& activeCachePath = "",
                                 const BookReadingStats* activeStats = nullptr);
};
