# TouchDesigner Plugin Build - Troubleshooting & Quick Fix

## ✅ Fixed: TD_INSTALLATION_PATH Issue

The build system now properly handles the TouchDesigner installation path!

### What Changed

1. **build.bat** - Now automatically:
   - Detects TouchDesigner installation at `C:\Program Files\Derivative\TouchDesigner`
   - Passes the path to CMake with `-DTD_INSTALLATION_PATH`
   - Provides helpful error messages if TouchDesigner isn't found

2. **CMakeLists.txt** - Now:
   - Accepts `TD_INSTALLATION_PATH` from build.bat
   - Uses local copies of SDK headers (included in this directory)
   - Falls back to TouchDesigner install directory if needed

3. **SDK Headers** - Included locally:
   - `TOP_CPlusPlusBase.h` - Main plugin base class
   - `CPlusPlus_Common.h` - Common definitions and macros
   - `BitMaskFlags.h` - Bitmask utility classes

## 🚀 Quick Start (Fixed!)

### Step 1: Build

```bash
cd C:\Users\savuo\Documents\code\analogtv-xscr\touch_plugin
build.bat
```

The build script will now:
- ✓ Check if CMake is installed
- ✓ Verify TouchDesigner installation
- ✓ Configure CMake with correct paths
- ✓ Compile the plugin
- ✓ Place DLL at: `build\bin\BlueRectTOP.dll`

### Step 2: Install

Copy the DLL to TouchDesigner Plugins folder:
```
C:\Users\<YourUsername>\AppData\Roaming\Derivative\TouchDesigner\Plugins
```

### Step 3: Use

1. Restart TouchDesigner
2. Create new TOP
3. Search "bluerect"
4. Connect image input
5. Done! 🎉

## 🔧 Troubleshooting

### "TouchDesigner not found at C:\Program Files\Derivative\TouchDesigner"

**Solution**: Edit `build.bat` and change this line:
```batch
set "TD_INSTALLATION_PATH=C:\Program Files\Derivative\TouchDesigner"
```

To your actual TouchDesigner installation path, e.g.:
```batch
set "TD_INSTALLATION_PATH=C:\Program Files (x86)\Derivative\TouchDesigner"
```

Or if installed elsewhere:
```batch
set "TD_INSTALLATION_PATH=D:\Software\TouchDesigner"
```

### "CMake configuration failed"

**Possible causes**:
1. CMake not installed → Install from https://cmake.org/download/
2. Visual Studio not installed → Install Visual Studio 2019+ with C++ workload
3. TouchDesigner path wrong → See solution above

**To debug**:
1. Open Command Prompt in touch_plugin folder
2. Run: `cmake --version` (check if CMake is installed)
3. Check the TD_INSTALLATION_PATH in build.bat
4. Try manual build (see below)

### Manual Build (if build.bat fails)

**Step 1**: Open Command Prompt in plugin folder

**Step 2**: Create build directory
```bash
mkdir build
cd build
```

**Step 3**: Configure CMake (replace path if needed)
```bash
cmake .. -G "Visual Studio 17 2022" -DTD_INSTALLATION_PATH="C:\Program Files\Derivative\TouchDesigner"
```

**Step 4**: Build
```bash
cmake --build . --config Release
```

**Output**: `bin\BlueRectTOP.dll`

## 📋 File Checklist

After build, you should have:

```
touch_plugin/
├── build/
│   ├── CMakeFiles/
│   ├── bin/
│   │   └── BlueRectTOP.dll  ✓ The compiled plugin!
│   └── CMakeCache.txt
├── BlueRectTOP.h            ✓ Plugin header
├── BlueRectTOP.cpp          ✓ Plugin source
├── TOP_CPlusPlusBase.h      ✓ SDK header (local copy)
├── CPlusPlus_Common.h       ✓ SDK header (local copy)
├── BitMaskFlags.h           ✓ SDK header (local copy)
├── CMakeLists.txt           ✓ Build config
└── build.bat                ✓ Build script
```

## ⚡ Visual Studio Users (Alternative)

If you prefer to build manually in Visual Studio:

**Step 1**: Open Visual Studio

**Step 2**: Create new C++ Project → Dynamic Library (DLL)

**Step 3**: Add files:
- BlueRectTOP.h
- BlueRectTOP.cpp
- TOP_CPlusPlusBase.h
- CPlusPlus_Common.h
- BitMaskFlags.h

**Step 4**: Project Settings:
- Release | x64
- Include Directories: 
  - `.` (current directory)
  - `C:\Program Files\Derivative\TouchDesigner\Samples\CPlusPlus\CPUMemoryTOP`

**Step 5**: Build → Release

**Output**: Usually in `Release\BlueRectTOP.dll`

## 🎯 Verify Build Success

After running `build.bat`, check:

```bash
dir build\bin\BlueRectTOP.dll
```

If you see the file listed, build was successful! ✓

If not, see troubleshooting section above.

## 📝 Next Steps After Successful Build

1. **Copy DLL**:
   ```
   copy build\bin\BlueRectTOP.dll %APPDATA%\Derivative\TouchDesigner\Plugins\
   ```

2. **Restart TouchDesigner**

3. **Test**:
   - Create new TOP
   - Search "Bluerect"
   - If found → Success! 🎉

## 💡 Pro Tips

- **Keep build directory**: Don't delete `build/` folder - it speeds up rebuilds
- **Clean rebuild**: Delete `build/` folder and run `build.bat` again
- **Quick test**: Use `build.bat` to rebuild after code changes
- **Visual inspection**: Open `build/CMakeCache.txt` to verify paths

## 🆘 Still Having Issues?

1. **Check error messages carefully** - They usually point to the problem
2. **Verify TouchDesigner installation** - Run: `dir "C:\Program Files\Derivative\TouchDesigner"`
3. **Update CMake** - Outdated CMake can cause issues
4. **Restart command prompt** - Sometimes PATH changes need a restart
5. **Check Windows environment** - Some corporate setups restrict compilers

## 📞 Additional Resources

- TouchDesigner Docs: https://derivative.ca/UserGuide/
- CMake Docs: https://cmake.org/cmake/help/latest/
- Visual Studio: https://visualstudio.microsoft.com/

---

**Status**: ✅ Build system now fixed and ready to use!

If `build.bat` doesn't work immediately, follow the troubleshooting steps above.
