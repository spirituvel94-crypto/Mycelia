# Mycelia: build without installing a compiler
1. Create a free GitHub account and a new repository.
2. Upload everything in this folder. The .github folder is hidden on some computers: if it did not upload, use "Add file > Create new file", name it .github/workflows/build.yml and paste the contents.
3. Open the Actions tab, wait for "build" to finish, download the artifact for your system.
4. Copy Mycelia.vst3 to C:\Program Files\Common Files\VST3 (Windows) or /Library/Audio/Plug-Ins/VST3 (Mac), then rescan in your DAW.
The Mac build is unsigned, so macOS may block it.
If the build fails, send Claude the red error lines.
