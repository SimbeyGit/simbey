# WebBrowser native tests

Open `WebBrowserSpike.sln` in Visual Studio 2008 and build Release for Win32 or x64. The solution builds QuadooForm first and uses the existing command-line build for the probe. That build recompiles all probe sources on each invocation. The Windows 7.0A SDK is selected when installed.

The probe uses the mirrored QuadooUI OLE hosting helper, QuadooForm sources, and published libraries. Its QuadooScript dispatch wrapper comes from `QuadooApplicationHostTests.lib`; private QuadooScript implementation sources are not required.

For command-line builds, first build the matching Release QuadooForm configuration, then run:

```bat
tests\platform\QuadooForm\WebBrowserSpike\build.cmd
tests\platform\QuadooForm\WebBrowserSpike\build.cmd x64
```

Outputs are under `tests/results/WebBrowserSpike`, with an `x64` subfolder. Run `WebBrowserSpike.exe` for the original MSHTML baseline, `--owned-bind` for HTTP/status/redirect behavior, `--interactions` for native form and Automation routing, and `--control` for the registered QuadooForm control. Fixtures listen only on loopback addresses.

To keep windows off the input desktop, invoke the executable through `tests/RunOnTestDesktop.cmd`. The application binding suite also has `QuadooApplicationTests.exe --webbrowser-only` in each Debug/Release and Win32/x64 configuration.

`test-certificate.ps1` starts a temporary loopback TLS fixture and checks rejection of an untrusted certificate. The certificate exists only in memory; the script does not install it in a certificate store. Select x64 with `-Platform x64`.
