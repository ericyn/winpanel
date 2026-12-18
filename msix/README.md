# Windows packaging

The portable build is the primary distribution for this fork. It includes `BatteryMonitor.exe` and the `History` directory. The history viewer depends on the x64 .NET 10 and Windows App Runtime 1.8 installations.

For a Store package, supply your own Partner Center identity, publisher and publisher display name to [build-msix.ps1](../scripts/build-msix.ps1). A packaged install uses Windows Startup Apps for sign-in settings. Verify the viewer and its framework dependencies on the target machine before distributing a package.
