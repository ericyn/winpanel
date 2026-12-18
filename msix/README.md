# Windows packaging

The portable build is the primary distribution for this fork. It includes `BatteryMonitor.exe` and the `History` directory. The history viewer depends on the x64 .NET 10 and Windows App Runtime 1.8 installations.

The MSIX template retains upstream identity placeholders. For a separate Store registration, supply your own Partner Center identity and publisher to [build-msix.ps1](../scripts/build-msix.ps1). A packaged install uses Windows Startup Apps for sign-in settings. Verify the viewer and its framework dependencies on the target machine before distributing a package.
