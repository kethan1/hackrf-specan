# Applies the project's include root, warnings and sanitizers to a target.
function(specan_configure_target target)
  target_include_directories(${target} PUBLIC ${PROJECT_SOURCE_DIR}/src)

  if (NOT MSVC)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
  endif()

  if (SPECAN_SANITIZE)
    target_compile_options(${target} PRIVATE -fsanitize=${SPECAN_SANITIZE} -fno-omit-frame-pointer)
    target_link_options(${target} PUBLIC -fsanitize=${SPECAN_SANITIZE})
  endif()
endfunction()
