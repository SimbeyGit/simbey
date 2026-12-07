param(
	[ValidateSet('Win32', 'x64')]
	[string]$Platform = 'Win32'
)

$ErrorActionPreference = 'Stop'
$resultRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\..\results\WebBrowserSpike'))
if ($Platform -eq 'x64') {
	$resultRoot = Join-Path $resultRoot 'x64'
}
$output = Join-Path $resultRoot 'control-certificate.log'
$key = [Security.Cryptography.RSA]::Create(2048)
$request = [Security.Cryptography.X509Certificates.CertificateRequest]::new(
	'CN=QuadooForm WebBrowser untrusted fixture', $key,
	[Security.Cryptography.HashAlgorithmName]::SHA256,
	[Security.Cryptography.RSASignaturePadding]::Pkcs1)
$certificate = $request.CreateSelfSigned([DateTimeOffset]::Now.AddDays(-1), [DateTimeOffset]::Now.AddDays(1))
$listener = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, 0)
$probe = $null
try {
	$listener.Start()
	$launch = @{
		FilePath = Join-Path $resultRoot 'WebBrowserSpike.exe'
		ArgumentList = '--control', ('https://127.0.0.1:{0}/' -f $listener.LocalEndpoint.Port)
		WindowStyle = 'Hidden'
		PassThru = $true
		RedirectStandardOutput = $output
		RedirectStandardError = Join-Path $resultRoot 'control-certificate-stderr.log'
	}
	$probe = Start-Process @launch
	$connections = 0
	$accepted = 0
	$pending = $listener.AcceptTcpClientAsync()
	$deadline = [DateTime]::UtcNow.AddSeconds(15)
	while (!$probe.HasExited -and [DateTime]::UtcNow -lt $deadline) {
		if (!$pending.Wait(100)) {
			continue
		}
		$client = $pending.GetAwaiter().GetResult()
		$connections++
		try {
			$stream = [Net.Security.SslStream]::new($client.GetStream())
			try {
				$handshake = $stream.AuthenticateAsServerAsync($certificate)
				try {
					if ($handshake.Wait(2000) -and $stream.IsAuthenticated) {
						$accepted++
					}
				} catch {
					# The client rejects the untrusted certificate.
				}
			} finally {
				$stream.Dispose()
			}
		} finally {
			$client.Dispose()
		}
		$pending = $listener.AcceptTcpClientAsync()
	}
	if (!$probe.HasExited -or $probe.ExitCode -ne 0 -or !$connections -or $accepted) {
		throw "Certificate fixture failed. Connections $connections. Accepted TLS sessions $accepted."
	}
	Add-Content -LiteralPath $output -Value "TLS handshake attempts $connections. Accepted TLS sessions $accepted."
	Get-Content -LiteralPath $output
} finally {
	$listener.Stop()
	if ($probe) {
		if (!$probe.HasExited) {
			$probe.Kill()
		}
		$probe.Dispose()
	}
	$certificate.Dispose()
	$key.Dispose()
}
