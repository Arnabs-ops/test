Assets folder
===============

This folder will hold downloaded CC0 textures and sky/HDR assets used by the renderer.

Use the downloader script:

PowerShell (from project root):

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\download_assets.ps1
```

When prompted, paste the direct URL for:
- terrain albedo (diffuse) image
- terrain normal map (optional)
- sky/HDR image (optional)

Recommended sources:
- https://polyhaven.com/ (HDRIs, skyboxes) — CC0
- https://ambientcg.com/ (PBR materials) — CC0

After downloading, you can run the application and I'll integrate texture loading into `src/main.cpp` to use the files.
