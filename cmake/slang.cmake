message(CHECK_START "Checking for slang library")
find_package(slang QUIET)

if(${slang_FOUND})
  message(CHECK_PASS "slang library found")
else()
  message(CHECK_FAIL "slang library not found")
endif()

function(link_slang target ACCESS)
  target_link_libraries(${target} ${ACCESS} slang::slang)
endfunction()
