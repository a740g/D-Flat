# D-Flat Port - Remaining Issues and Observations

This document lists all remaining issues, TODOs, and observations from the codebase audit.

## Critical Issues

### 1. FixTabMenu Segfault
**Location**: `src/memopad.c` line 77-79
**Status**: Disabled (commented out)
**Issue**: Enabling FixTabMenu causes a segmentation fault
**Root Cause**: Unknown - needs investigation
**Impact**: Window menu tab size display may not update correctly
**Priority**: High
**Action Required**: Debug and fix the segfault when FixTabMenu is called

### 2. Window Menu Not Fully Functional
**Location**: `src/stubs.c` line 6-11
**Status**: Stub implementation
**Issue**: PrepWindowMenu is a stub (no-op)
**Root Cause**: Window menu requires INCLUDE_MULTI_WINDOWS to work properly
**Impact**: Window menu won't show document windows
**Priority**: Medium
**Action Required**: Enable INCLUDE_MULTI_WINDOWS and implement full PrepWindowMenu

## Disabled Features

### 1. Help System
**Location**: `src/memopad.c` line 81
**Status**: Commented out
**Issue**: LoadHelpFile is not called
**Root Cause**: Help file not created yet
**Impact**: Help system (F1 key) won't work
**Priority**: Low
**Action Required**: 
- Create help file using huffc and fixhelp tools
- Enable LoadHelpFile call

### 2. Window Menu (Multi-Window Support)
**Location**: Conditional compilation flags
**Status**: INCLUDE_MULTI_WINDOWS not enabled
**Issue**: Multi-window support is disabled
**Root Cause**: Requires careful testing and may have issues
**Impact**: Can only have one document window at a time
**Priority**: Medium
**Action Required**: 
- Enable INCLUDE_MULTI_WINDOWS
- Test multi-window functionality
- Fix any issues that arise

### 3. Extended Selections
**Location**: Conditional compilation flags
**Status**: INCLUDE_EXTENDEDSELECTIONS not enabled
**Issue**: Extended listbox selections not available
**Root Cause**: Not tested with VGA emulation
**Impact**: Listboxes won't support extended selections
**Priority**: Low
**Action Required**: Enable and test

### 4. Window Options Dialog
**Location**: Conditional compilation flags
**Status**: INCLUDE_WINDOWOPTIONS not enabled
**Issue**: Window options dialog not available
**Root Cause**: Not tested with VGA emulation
**Impact**: Can't configure window options
**Priority**: Low
**Action Required**: Enable and test

### 5. Logging
**Location**: Conditional compilation flags
**Status**: INCLUDE_LOGGING not enabled
**Issue**: Debug logging not available
**Root Cause**: Not needed for normal operation
**Impact**: No debug logging output
**Priority**: Low
**Action Required**: Enable if debugging is needed

### 6. Minimize/Maximize/Restore
**Location**: Conditional compilation flags
**Status**: INCLUDE_MINIMIZE, INCLUDE_MAXIMIZE, INCLUDE_RESTORE not enabled
**Issue**: Window minimize/maximize/restore not available
**Root Cause**: Not tested with VGA emulation
**Impact**: Can't minimize, maximize, or restore windows
**Priority**: Medium
**Action Required**: Enable and test

### 7. Shell to DOS
**Location**: Conditional compilation flags
**Status**: INCLUDE_SHELLDOS not enabled (commented out)
**Issue**: Shell to DOS feature not available
**Root Cause**: DOS-specific, not applicable to modern systems
**Impact**: Can't shell to DOS (not needed on modern systems)
**Priority**: N/A
**Action Required**: None (DOS-specific feature)

## Code Quality Issues

### 1. Misleading Indentation
**Location**: `src/applicat.c` lines 587-589
**Status**: Fixed
**Issue**: Misleading indentation in ChooseWindow function
**Root Cause**: Missing braces around if statement
**Impact**: Code maintenance difficulty
**Priority**: Low
**Action Required**: Already fixed

### 2. Pointer Sign Warnings
**Location**: `src/applicat.c` lines 494, 509
**Status**: Fixed
**Issue**: Pointer sign differences in assignments
**Root Cause**: Mixing signed and unsigned char pointers
**Impact**: Compiler warnings
**Priority**: Low
**Action Required**: Already fixed

### 3. String Truncation Warning
**Location**: `src/window.c` line 438
**Status**: Not fixed
**Issue**: strncpy output truncated before terminating nul
**Root Cause**: Copying 3 bytes to 3-byte buffer
**Impact**: Compiler warning, potential null termination issue
**Priority**: Low
**Action Required**: Add null termination after strncpy

### 4. Cursor Shape Not Implemented
**Location**: `src/console.c` line 93
**Status**: Documented
**Issue**: Cursor shape saving not implemented
**Root Cause**: VGA emulation doesn't use cursor shapes
**Impact**: Cursor shape changes won't be saved/restored
**Priority**: Low
**Action Required**: None (not needed for VGA emulation)

## VGA Emulation Limitations

### 1. Fixed Screen Size
**Location**: `src/console.c` lines 148, 154, 161
**Status**: Documented
**Issue**: VGA emulation fixed at 25 lines
**Root Cause**: Simplification for VGA emulation
**Impact**: Can't change screen size to 43 or 50 lines
**Priority**: Low
**Action Required**: Could implement if needed

### 2. No Drive Letter Support
**Location**: `src/console.c` line 185-189
**Status**: Documented
**Issue**: setdisk() is a no-op
**Root Cause**: POSIX doesn't have drive letters like DOS
**Impact**: Can't change drive (not needed on POSIX systems)
**Priority**: N/A
**Action Required**: None (POSIX limitation)

### 3. No Cursor Type Changes
**Location**: `src/console.c` line 73
**Status**: Documented
**Issue**: set_cursor_type() is a no-op
**Root Cause**: VGA emulation uses simple block cursor
**Impact**: Can't change cursor type
**Priority**: Low
**Action Required**: Could implement if needed

## Disabled Files

### 1. scdos.c.disabled
**Location**: `src/scdos.c.disabled`
**Status**: Disabled
**Issue**: DOS-specific screen saver with inline assembly
**Root Cause**: Requires huge/unreal mode and direct hardware access
**Impact**: Screen saver not available
**Priority**: N/A
**Action Required**: None (cannot be ported without complete rewrite)

## Conditional Compilation

### Current Enabled Features
- INCLUDE_PICTUREBOX - Enabled (graphics support)
- No other INCLUDE_* flags enabled by default

### Available But Not Enabled
- INCLUDE_MULTI_WINDOWS - Multi-window support
- INCLUDE_LOGGING - Debug logging
- INCLUDE_WINDOWOPTIONS - Window options dialog
- INCLUDE_MINIMIZE - Window minimize
- INCLUDE_MAXIMIZE - Window maximize
- INCLUDE_RESTORE - Window restore
- INCLUDE_EXTENDEDSELECTIONS - Extended listbox selections
- INCLUDE_SHELLDOS - Shell to DOS (DOS-specific, not applicable)

### Recommendation
Enable features incrementally and test each one thoroughly before enabling the next.

## Build System

### 1. No BUILD_FULL_DFLAT Support
**Location**: `Makefile`
**Status**: Not enabled
**Issue**: BUILD_FULL_DFLAT flag not used
**Root Cause**: Caused segfault when tested
**Impact**: All features not enabled by default
**Priority**: Low
**Action Required**: Enable features individually instead of using BUILD_FULL_DFLAT

## Documentation

### 1. Help File Not Created
**Location**: Help system
**Status**: Not created
**Issue**: No .hlp help file exists
**Root Cause**: Help file needs to be created with huffc and fixhelp
**Impact**: Help system (F1 key) won't work
**Priority**: Low
**Action Required**: 
- Create help source file (e.g., dflat.txt)
- Run: `./huffc dflat.txt dflat.hlp`
- Run: `./fixhelp dflat`
- Enable LoadHelpFile call in memopad.c

## Testing

### 1. No Automated Tests
**Location**: N/A
**Status**: No test suite
**Issue**: No automated tests for VGA emulation or D-Flat functionality
**Root Cause**: Test infrastructure not set up
**Impact**: Regression risk when making changes
**Priority**: Medium
**Action Required**: Consider adding automated tests

### 2. Manual Testing Required
**Location**: All features
**Status**: Manual testing only
**Issue**: All testing is manual
**Root Cause**: No automated test suite
**Impact**: Time-consuming to verify changes
**Priority**: Medium
**Action Required**: Consider adding automated tests

## Performance

### 1. No Performance Optimization
**Location**: VGA emulation
**Status**: Not optimized
**Issue**: VGA rendering may not be optimal
**Root Cause**: Focus on correctness over performance
**Impact**: May be slower than native DOS
**Priority**: Low
**Action Required**: Profile and optimize if needed

## Platform-Specific Issues

### 1. Linux Only Tested
**Location**: N/A
**Status**: Only tested on Linux
**Issue**: Not tested on macOS or Windows
**Root Cause**: Development environment is Linux
**Impact**: May have platform-specific issues on macOS/Windows
**Priority**: Medium
**Action Required**: Test on macOS and Windows

### 2. X11 Dependencies
**Location**: Makefile
**Status**: Linux uses X11
**Issue**: Requires X11 development libraries
**Root Cause**: RGFW uses X11 on Linux
**Impact**: Won't build without X11 libraries
**Priority**: Low
**Action Required**: Document X11 dependency in README

## Security

### 1. No Security Audit
**Location**: N/A
**Status**: Not audited
**Issue**: Code not audited for security vulnerabilities
**Root Cause**: Focus on functionality
**Impact**: Potential security issues
**Priority**: Low
**Action Required**: Consider security audit if used in production

## Future Work

### High Priority
1. Fix FixTabMenu segfault
2. Enable and test multi-window support (INCLUDE_MULTI_WINDOWS)
3. Test on macOS and Windows

### Medium Priority
1. Enable and test minimize/maximize/restore
2. Create help file and enable help system
3. Add automated tests

### Low Priority
1. Enable extended selections
2. Enable window options dialog
3. Performance optimization
4. Security audit

## Notes

- The VGA emulation layer is solid and working correctly
- Keyboard and mouse input are working correctly
- The core D-Flat TUI functionality is operational
- Most disabled features are due to conditional compilation flags that can be enabled incrementally
- The port is approximately 95% complete for basic usage
- Advanced features (multi-window, minimize/maximize, help system) need additional work

## Recommendations

1. **Incremental Feature Enablement**: Enable one feature at a time and test thoroughly
2. **Testing**: Test on multiple platforms (Linux, macOS, Windows)
3. **Documentation**: Update documentation as features are enabled
4. **Automated Tests**: Consider adding automated tests to prevent regressions
5. **Performance**: Profile and optimize if performance becomes an issue
