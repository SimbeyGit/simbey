Add-Type -AssemblyName System.Drawing
$large = New-Object Drawing.Bitmap 80,80
$image = New-Object Drawing.Bitmap 20,20
$graphics = [Drawing.Graphics]::FromImage($large)
$output = [Drawing.Graphics]::FromImage($image)
$ink = New-Object Drawing.Pen ([Drawing.ColorTranslator]::FromHtml('#485b6c')),4
$blue = New-Object Drawing.SolidBrush ([Drawing.ColorTranslator]::FromHtml('#377ab2'))
$pale = New-Object Drawing.SolidBrush ([Drawing.ColorTranslator]::FromHtml('#eaf4fc'))
$thumb = New-Object Drawing.SolidBrush ([Drawing.ColorTranslator]::FromHtml('#79afd8'))
$white = New-Object Drawing.Pen ([Drawing.Color]::White),4
$stream = New-Object IO.MemoryStream
$writer = New-Object IO.BinaryWriter $stream
try
{
	$graphics.SmoothingMode = [Drawing.Drawing2D.SmoothingMode]::AntiAlias
	$graphics.FillRectangle($pale,4,32,72,12)
	$graphics.DrawRectangle($ink,4,32,72,12)
	$graphics.FillRectangle($blue,8,36,33,4)
	foreach($x in 8,24,40,56,72)
	{
		$graphics.DrawLine($ink,$x,56,$x,64)
	}
	$points = [Drawing.Point[]]@([Drawing.Point]::new(34,16),[Drawing.Point]::new(50,16),[Drawing.Point]::new(50,44),[Drawing.Point]::new(42,52),[Drawing.Point]::new(34,44))
	$graphics.FillPolygon($thumb,$points)
	$graphics.DrawPolygon($ink,$points)
	$graphics.DrawLine($white,39,22,45,22)
	$output.InterpolationMode = [Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
	$output.DrawImage($large,0,0,20,20)
	$image.Save((Join-Path $PSScriptRoot 'TrackBar.png'),[Drawing.Imaging.ImageFormat]::Png)
	# ICO directory, followed by an uncompressed BGRA DIB and its AND mask.
	foreach($value in 0,1,1)
	{
		$writer.Write([uint16]$value)
	}
	foreach($value in 20,20,0,0)
	{
		$writer.Write([byte]$value)
	}
	$writer.Write([uint16]1)
	$writer.Write([uint16]32)
	$writer.Write([uint32]1720)
	$writer.Write([uint32]22)
	foreach($value in 40,20,40)
	{
		$writer.Write([int]$value)
	}
	$writer.Write([uint16]1)
	$writer.Write([uint16]32)
	foreach($value in 0,1600,0,0,0,0)
	{
		$writer.Write([uint32]$value)
	}
	for($y=19;$y -ge 0;$y--)
	{
		for($x=0;$x -lt 20;$x++)
		{
			$pixel = $image.GetPixel($x,$y)
			$writer.Write([byte[]]@($pixel.B,$pixel.G,$pixel.R,$pixel.A))
		}
	}
	for($y=19;$y -ge 0;$y--)
	{
		$mask = [uint32]0
		for($x=0;$x -lt 20;$x++)
		{
			if($image.GetPixel($x,$y).A -eq 0)
			{
				$mask = $mask -bor ([uint32]1 -shl (31-$x))
			}
		}
		$writer.Write([byte[]]@(($mask -shr 24),($mask -shr 16 -band 255),($mask -shr 8 -band 255),($mask -band 255)))
	}
	$writer.Flush()
	[IO.File]::WriteAllBytes((Join-Path $PSScriptRoot 'TrackBar.ico'),$stream.ToArray())
}
finally
{
	$writer.Dispose()
	$stream.Dispose()
	$graphics.Dispose()
	$output.Dispose()
	$ink.Dispose()
	$blue.Dispose()
	$pale.Dispose()
	$thumb.Dispose()
	$white.Dispose()
	$large.Dispose()
	$image.Dispose()
}
