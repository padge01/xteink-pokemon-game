#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

class HalStorage;
class FsFile {
  friend class HalStorage;
  std::vector<uint8_t>* bytes = nullptr;

 public:
  uint64_t fileSize64() const { return bytes->size(); }
  int read(void* data, size_t size);
  size_t write(const void* data, size_t size);
  bool sync();
  bool close();
};

class HalStorage {
 public:
  std::map<std::string, std::vector<uint8_t>> files;
  size_t limit = SIZE_MAX;
  unsigned writes = 0;
  bool open = false, online = true, failRead = false, failSync = false, corruptWrite = false;
  bool ready() const { return online; }
  bool exists(const char* path) const { return files.count(path); }
  bool ensureDirectoryExists(const char*) const { return online; }
  bool openFileForRead(const char*, const char* path, FsFile& file) {
    if (!online || open || !exists(path)) return false;
    file.bytes = &files[path];
    return open = true;
  }
  bool openFileForWrite(const char*, const char* path, FsFile& file) {
    if (!online || open) return false;
    ++writes;
    files[path].clear();
    return openFileForRead("", path, file);
  }
};
inline HalStorage Storage;

inline int FsFile::read(void* data, size_t size) {
  if (Storage.failRead || size > bytes->size()) return -1;
  std::memcpy(data, bytes->data(), size);
  return size;
}
inline size_t FsFile::write(const void* data, size_t size) {
  const auto* first = static_cast<const uint8_t*>(data);
  bytes->assign(first, first + std::min(size, Storage.limit));
  if (Storage.corruptWrite && !bytes->empty()) bytes->back() ^= 1;
  return bytes->size();
}
inline bool FsFile::sync() { return !Storage.failSync; }
inline bool FsFile::close() {
  bytes = nullptr;
  Storage.open = false;
  return true;
}
