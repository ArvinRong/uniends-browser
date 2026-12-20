import os
from pathlib import Path
source = Path(os.environ['BB10_DEPS']) / Path('deps/llvm-toolchain-18_18.1.3/libcxx/src/filesystem')
path = Path(os.environ['BB10_DEPS']) / Path('deps/llvm-toolchain-18_18.1.3/libcxx/include/__config')
text = path.read_text()
marker = '// BB10 QNX: real POSIX allocation, no C11 aligned_alloc in this libc.'
if marker not in text:
    anchor = '#  if defined(_LIBCPP_HAS_NO_LIBRARY_ALIGNED_ALLOCATION) || (!defined(__cpp_aligned_new) || __cpp_aligned_new < 201606)'
    assert text.count(anchor) == 1
    text = text.replace(anchor, marker + '''
#  if defined(__QNXNTO__)
#    define _LIBCPP_HAS_NO_C11_ALIGNED_ALLOC
#  endif

''' + anchor)
    path.write_text(text)

path = path.with_name('locale.h')
text = path.read_text()
anchor = '#if defined(_LIBCPP_HAS_NO_LOCALIZATION)'
replacement = '''// QNX's plain C locale API remains usable without C++ locale facets.
#if defined(_LIBCPP_HAS_NO_LOCALIZATION) && !defined(__QNXNTO__)'''
if replacement not in text:
    assert text.count(anchor) == 1
    path.write_text(text.replace(anchor, replacement))

# On this POSIX target native paths are byte strings.  C++20 char8_t paths
# carry the same UTF-8 bytes and do not require C++ locale facets.
path = path.parent / '__filesystem/path.h'
text = path.read_text()
marker = '// BB10: copy char8_t UTF-8 code units into the native byte path.'
if marker not in text:
    anchor = 'template <>\nstruct _PathCVT<__path_value> {'
    replacement = '''#  if defined(__QNXNTO__) && defined(_LIBCPP_HAS_NO_LOCALIZATION) && defined(__cpp_char8_t)
// BB10: copy char8_t UTF-8 code units into the native byte path.
template <>
struct _PathCVT<char8_t> {
  template <class _Iter, class _End>
  _LIBCPP_HIDE_FROM_ABI static void __append_range(__path_string& __dest, _Iter __b, _End __e) {
    for (; __b != __e; ++__b)
      __dest.push_back(static_cast<char>(*__b));
  }
  template <class _Iter>
  _LIBCPP_HIDE_FROM_ABI static void __append_range(__path_string& __dest, _Iter __b, _NullSentinel) {
    for (; *__b != char8_t{}; ++__b)
      __dest.push_back(static_cast<char>(*__b));
  }
  template <class _Source>
  _LIBCPP_HIDE_FROM_ABI static void __append_source(__path_string& __dest, _Source const& __s) {
    using _Traits = __is_pathable<_Source>;
    __append_range(__dest, _Traits::__range_begin(__s), _Traits::__range_end(__s));
  }
};
#  endif

''' + anchor
    assert text.count(anchor) == 1
    path.write_text(text.replace(anchor, replacement))

path = source / 'operations.cpp'
text = path.read_text()
anchor = '#if defined(_LIBCPP_WIN32API) || defined(__MVS__)\n#  define REMOVE_ALL_USE_DIRECTORY_ITERATOR'
replacement = '#if defined(_LIBCPP_WIN32API) || defined(__MVS__) || defined(__QNXNTO__)\n#  define REMOVE_ALL_USE_DIRECTORY_ITERATOR'
if replacement not in text:
    assert text.count(anchor) == 1
    path.write_text(text.replace(anchor, replacement))

path = source / 'time_utils.h'
text = path.read_text()
anchor = '#elif defined(__MVS__)'
replacement = '''#elif defined(__QNXNTO__)
// This BB10 stat ABI exposes whole seconds, with no nanosecond fields.
inline TimeSpec extract_mtime(StatT const& st) { return {st.st_mtime, 0}; }
inline TimeSpec extract_atime(StatT const& st) { return {st.st_atime, 0}; }
#elif defined(__MVS__)'''
if replacement not in text:
    assert text.count(anchor) == 1
    path.write_text(text.replace(anchor, replacement))
path = source / 'operations.cpp'
text = path.read_text()
anchor = '#if __has_include(<sys/sendfile.h>)'
replacement = '''#if defined(__QNXNTO__)
#  define _LIBCPP_FILESYSTEM_USE_POSIX_RW
#elif __has_include(<sys/sendfile.h>)'''
if replacement not in text:
    assert text.count(anchor) == 1
    text = text.replace(anchor, replacement)
    anchor = '#if defined(_LIBCPP_FILESYSTEM_USE_SENDFILE)'
    replacement = '''#if defined(_LIBCPP_FILESYSTEM_USE_POSIX_RW)
bool copy_file_impl(FileDescriptor& read_fd, FileDescriptor& write_fd, error_code& ec) {
  // Keep the existing descriptor RAII owners; copy through real native I/O.
  char buffer[16384];
  for (;;) {
    ssize_t count;
    do { count = ::read(read_fd.fd, buffer, sizeof buffer); } while (count < 0 && errno == EINTR);
    if (count < 0) { ec = capture_errno(); return false; }
    if (!count) { ec.clear(); return true; }
    ssize_t written = 0;
    while (written < count) {
      ssize_t step;
      do { step = ::write(write_fd.fd, buffer + written, count - written); } while (step < 0 && errno == EINTR);
      if (step < 0) { ec = capture_errno(); return false; }
      if (!step) { ec = make_error_code(errc::io_error); return false; }
      written += step;
    }
  }
}
#elif defined(_LIBCPP_FILESYSTEM_USE_SENDFILE)'''
    assert text.count(anchor) == 1
    path.write_text(text.replace(anchor, replacement))
