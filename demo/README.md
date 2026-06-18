Demo assets and recording instructions

1. Record a 5-8 minute video showing:
   - Project overview and team members
   - Architecture diagram and where C core runs
   - Live demo: run `bin\app.exe --force-demo --translate "Hello world" "francais"`
   - Show tests: `bin\test.exe`
   - Describe API integration and where keys are configured

2. Suggested commands to record (PowerShell):

```powershell
# Build
mingw32-make
# Run a demo translation
$env:TRANSLATION_API_MODE='demo'; .\bin\app.exe --force-demo --translate "Hello world" "francais"
# Run tests
$env:TRANSLATION_API_MODE='demo'; .\bin\test.exe
```

3. Upload the video to YouTube or another host and add the link to `README.md`.
