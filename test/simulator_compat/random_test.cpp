#include <esp_random.h>

#include <cassert>
#include <cstring>
int main() {
  unsigned char first[32] = {}, second[32] = {};
  esp_fill_random(first, sizeof(first));
  esp_fill_random(second, sizeof(second));
  assert(std::memcmp(first, second, sizeof(first)) != 0);
  esp_fill_random(nullptr, 0);
}
