# Installs a downloaded update of GIMPCraft once GIMP has quit. GIMP copies this
# script out of itself, together with a file of settings, and starts it right
# before it is gone: see gimp-updater.c.
#
# Taken from Dafin (https://github.com/laur23212/Dafin, GPL version 3), which
# updates itself the same way.
#
# Only ASCII characters here: Windows PowerShell reads a script in the code page
# of the system. The words shown come from the settings, in UTF-8.

param (
    [Parameter(Mandatory = $true)][string]$Settings,
    [switch]$NoWindow
)

$config = [System.IO.File]::ReadAllText($Settings) | ConvertFrom-Json
$processId = $config.pid
$installer = $config.installer
$installDir = $config.installDir
$exe = $config.exe
$text = $config.texts
$work = $config.workDir

# What GIMP and this script tell each other. $running holds this script's process
# ID as long as it works, $windowMarker as long as its window is up: a GIMP opened
# meanwhile quits, and brings the window forward (gimp_updater_yield_to_installer).
$previous = Join-Path $work 'previous'
$marker = Join-Path $work 'started-ok'
$result = Join-Path $work 'install-result'
$running = Join-Path $work 'install-running'
$relaunchRequest = Join-Path $work 'relaunch-after-install'
$windowMarker = Join-Path $work 'install-window'
$copyLog = Join-Path $work 'install-copy.log'
$setupLog = Join-Path $work 'install-setup.log'
$robocopy = Join-Path $env:SystemRoot 'System32\robocopy.exe'

# Installed for everybody, or only for this user? The first needs the permission
# of an administrator, the second must not have it: the update would go to the
# administrator's own folder.
$forEverybody = $false
foreach ($key in (Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*', 'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\*' -ErrorAction SilentlyContinue)) {
    if ($key.InstallLocation -and $key.InstallLocation.TrimEnd('\') -eq $installDir.TrimEnd('\')) { $forEverybody = $true }
}

# The name of the program has the version of GIMP in it, so it can change.
function Find-Exe {
    if (-not (Test-Path -LiteralPath $exe)) {
        $script:exe = Join-Path $installDir 'bin\gimp.exe'
    }
}

function Set-Result([string]$value) {
    try { [System.IO.File]::WriteAllText($result, $value) } catch {}
}
try { [System.IO.File]::WriteAllText($running, [string]$PID) } catch {}
try {
Remove-Item -LiteralPath $result -Force -ErrorAction SilentlyContinue
Remove-Item -LiteralPath $windowMarker -Force -ErrorAction SilentlyContinue

# ---- The window -------------------------------------------------------------------------------
# It looks like an image window of GIMP: a canvas with rulers, and a status bar with the progress.
# A brush paints across the canvas while the update installs. When it is done, the paint shines,
# Wilber appears in it, and is selected: marching ants walk around him, next to Open GIMPCraft. If
# the window cannot be made (no WPF, a locked-down machine), everything below still runs without
# it, exactly as before: $ui stays $null and Pump only sleeps.
$ui = $null
$state = @{
    From = 0.0; To = 0.04; Expect = 3.0; Fraction = 0.0; Target = 0.0; Shown = 0.0; Speed = 0.0
    Clock = [System.Diagnostics.Stopwatch]::StartNew()
    Frame = [System.Diagnostics.Stopwatch]::StartNew(); Last = 0.0
    Finished = $false; Action = $null; Percent = 0
    Path = @(); Length = 0.0; Drawn = -1.0
    Done = -1.0; Drops = New-Object System.Collections.ArrayList
    Random = New-Object System.Random 7
    Colors = '#7A4BD8', '#2F7FE8', '#1FB6C9', '#3DBB6C', '#F5C02C', '#F28A24', '#E8436A'
}

function Bring-Forward {
    if (-not $ui) { return }
    try {
        $w = $ui.Window
        if ($w.WindowState -eq 'Minimized') { $w.WindowState = 'Normal' }
        $w.Topmost = $true
        $null = $w.Activate()
        $w.Topmost = $false
    } catch {}
}

# Runs the window for a while (animation, clicks), or only waits when there is no window.
function Pump([int]$milliseconds) {
    if (-not $ui) { Start-Sleep -Milliseconds $milliseconds; return }
    if (Test-Path -LiteralPath $relaunchRequest) {
        # GIMP was opened while this works: show where the update is instead.
        Remove-Item -LiteralPath $relaunchRequest -Force -ErrorAction SilentlyContinue
        Bring-Forward
    }
    $frame = New-Object System.Windows.Threading.DispatcherFrame
    $timer = New-Object System.Windows.Threading.DispatcherTimer
    $timer.Interval = [System.TimeSpan]::FromMilliseconds($milliseconds)
    $timer.Tag = $frame
    $timer.Add_Tick({ param($s, $e) $s.Stop(); $s.Tag.Continue = $false })
    $timer.Start()
    [System.Windows.Threading.Dispatcher]::PushFrame($frame)
}

# One stretch of the bar: from..to, expected to take about `seconds`. Real progress (Set-Fraction)
# moves it when there is some; otherwise it creeps on its own so it never looks stuck, and stops
# short of the end until the step is really over.
function Set-Step([double]$from, [double]$to, [double]$seconds, [string]$status, [string]$detail) {
    $state.From = $from; $state.To = $to; $state.Expect = [Math]::Max(1.0, $seconds); $state.Fraction = 0.0
    $state.Clock = [System.Diagnostics.Stopwatch]::StartNew()
    if ($state.Target -lt $from) { $state.Target = $from }
    if ($ui) {
        $ui.Status.Text = $status
        $ui.Detail.Text = $detail
    }
}

function Set-Fraction([double]$fraction) {
    if ($fraction -gt 1) { $fraction = 1 }
    if ($fraction -gt $state.Fraction) { $state.Fraction = $fraction }
    $creep = 0.92 * (1 - [Math]::Exp(-$state.Clock.Elapsed.TotalSeconds / $state.Expect))
    $p = [Math]::Max([Math]::Min($state.Fraction, 0.98), $creep)
    $target = $state.From + ($state.To - $state.From) * $p
    if ($target -gt $state.Target) { $state.Target = $target }
}

# Counts how often `Pattern` appears in a log another process is still writing (robocopy's file
# list, the installer's "Dest filename:" lines), reading only what was added since last time.
function Read-Log($watch) {
    try {
        if (-not (Test-Path -LiteralPath $watch.Path)) { return }
        $fs = [System.IO.File]::Open($watch.Path, 'Open', 'Read', 'ReadWrite, Delete')
        try {
            $length = $fs.Length
            if ($length -le $watch.Offset) { return }
            $null = $fs.Seek($watch.Offset, 'Begin')
            $buffer = New-Object byte[] ([int][Math]::Min(4194304, $length - $watch.Offset))
            $read = $fs.Read($buffer, 0, $buffer.Length)
            $watch.Offset += $read
            $chunk = $watch.Carry + [System.Text.Encoding]::GetEncoding(28591).GetString($buffer, 0, $read)
            $found = [regex]::Matches($chunk, $watch.Pattern)
            $watch.Count += $found.Count
            $keep = [Math]::Max(0, $chunk.Length - 64)
            if ($found.Count -gt 0) {
                $end = $found[$found.Count - 1].Index + $found[$found.Count - 1].Length
                if ($end -gt $keep) { $keep = $end }
            }
            $watch.Carry = $chunk.Substring($keep)
        } finally { $fs.Dispose() }
    } catch {}
}

# The stroke, as many short lines: x, y and the length up to there. It is a wave which grows.
function New-StrokePath {
    $width = 508.0; $height = 188.0
    $points = New-Object System.Collections.ArrayList
    $length = 0.0; $px = 0.0; $py = 0.0
    for ($i = 0; $i -le 240; $i++) {
        $t = $i / 240.0
        $x = 34 + ($width - 74) * $t
        $y = $height * 0.53 + [Math]::Sin($t * 2.5 * [Math]::PI + 0.5) * (34 + 14 * $t) - 8 * $t
        if ($i -gt 0) { $length += [Math]::Sqrt(($x - $px) * ($x - $px) + ($y - $py) * ($y - $py)) }
        $px = $x; $py = $y
        $null = $points.Add(@($x, $y, $length))
    }
    $state.Path = $points
    $state.Length = $length
}

# Lays the bristles of the brush next to each other. Each one leaves its own line, a bit lighter
# or darker and not always there, so that together they look like paint and not like a tube.
function New-Strokes {
    $r = $state.Random
    $colors = $state.Colors
    $bristles = @(,@(0.0, 40.0, 0.0, 1.0))
    for ($i = 0; $i -lt 15; $i++) {
        $offset = -18.5 + 37.0 * $i / 14
        $shade = ($r.NextDouble() - 0.5) * 0.5
        $bristles += ,@($offset, (1.6 + $r.NextDouble() * 2.2), $shade, (0.45 + $r.NextDouble() * 0.4))
    }
    # The bristles are drawn once, whole, and kept as a picture. Painting only moves the edge which
    # uncovers them: drawing 16 lines again for every frame made the window stutter.
    $ink = New-Object System.Windows.Controls.Canvas
    $picture = New-Object System.Windows.Controls.Canvas
    $picture.CacheMode = New-Object System.Windows.Media.BitmapCache 2.0
    $null = $ink.Children.Add($picture)
    $null = $ui.Paint.Children.Add($ink)
    $ui.Ink = $ink
    foreach ($b in $bristles) {
        $figure = New-Object System.Windows.Media.PathFigure
        $line = New-Object System.Windows.Media.PolyLineSegment
        $n = $state.Path.Count
        for ($i = 0; $i -lt $n; $i++) {
            $before = $state.Path[[Math]::Max(0, $i - 1)]; $after = $state.Path[[Math]::Min($n - 1, $i + 1)]
            $dx = $after[0] - $before[0]; $dy = $after[1] - $before[1]
            $d = [Math]::Sqrt($dx * $dx + $dy * $dy)
            $point = New-Object System.Windows.Point (($state.Path[$i][0] - $dy / $d * $b[0]), ($state.Path[$i][1] + $dx / $d * $b[0]))
            if ($i -eq 0) { $figure.StartPoint = $point } else { $line.Points.Add($point) }
        }
        $figure.Segments.Add($line)
        $geometry = New-Object System.Windows.Media.PathGeometry
        $geometry.Figures.Add($figure)
        $paint = New-Object System.Windows.Media.LinearGradientBrush
        $paint.MappingMode = 'Absolute'
        $paint.StartPoint = New-Object System.Windows.Point 20, 0
        $paint.EndPoint = New-Object System.Windows.Point 490, 40
        for ($i = 0; $i -lt $colors.Count; $i++) {
            $c = [System.Windows.Media.ColorConverter]::ConvertFromString($colors[$i])
            $to = 0; if ($b[2] -gt 0) { $to = 255 }
            $k = [Math]::Abs($b[2])
            $c = [System.Windows.Media.Color]::FromRgb([byte]($c.R + ($to - $c.R) * $k), [byte]($c.G + ($to - $c.G) * $k), [byte]($c.B + ($to - $c.B) * $k))
            $paint.GradientStops.Add((New-Object System.Windows.Media.GradientStop -ArgumentList $c, ($i / ($colors.Count - 1.0))))
        }
        $paint.Freeze()
        $path = New-Object System.Windows.Shapes.Path
        $path.Data = $geometry
        $path.Stroke = $paint
        $path.StrokeThickness = $b[1]
        $path.Opacity = $b[3]
        $path.StrokeLineJoin = 'Round'
        $path.StrokeStartLineCap = 'Round'
        $path.StrokeEndLineCap = 'Round'
        $null = $picture.Children.Add($path)
    }
    # The edge of the wet paint, ragged as bristles leave it, around the tip of the brush. All
    # that is left of it shows.
    $edge = New-Object System.Windows.Media.PathFigure
    $edge.StartPoint = New-Object System.Windows.Point -700, -300
    $corners = New-Object System.Windows.Media.PolyLineSegment
    $corners.Points.Add((New-Object System.Windows.Point 0, -300))
    for ($y = -36; $y -le 36; $y += 3) {
        $back = [Math]::Abs($y) * 0.2 + $r.NextDouble() * 5
        $corners.Points.Add((New-Object System.Windows.Point (2 - $back), $y))
    }
    $corners.Points.Add((New-Object System.Windows.Point 0, 300))
    $corners.Points.Add((New-Object System.Windows.Point -700, 300))
    $edge.Segments.Add($corners)
    $edge.IsClosed = $true
    $uncovered = New-Object System.Windows.Media.PathGeometry
    $uncovered.Figures.Add($edge)
    $ui.Edge = New-Object System.Windows.Media.TranslateTransform
    $uncovered.Transform = $ui.Edge
    $ui.Uncovered = $uncovered
    $ink.Clip = $uncovered
    # The light which runs over the wet paint
    $gloss = New-Object System.Windows.Shapes.Path
    $gloss.Data = $picture.Children[0].Data
    $gloss.StrokeThickness = 40; $gloss.StrokeStartLineCap = 'Round'; $gloss.StrokeEndLineCap = 'Round'
    $gloss.StrokeLineJoin = 'Round'; $gloss.Opacity = 0
    $gloss.Stroke = $ui.GlossBrush
    $null = $ui.Paint.Children.Add($gloss)
    $ui.Gloss = $gloss
    $state.Tints = @($colors | ForEach-Object { [System.Windows.Media.ColorConverter]::ConvertFromString($_) })
}

# Paints up to a part of the way, and puts the brush there.
function Set-Stroke([double]$fraction) {
    if ([Math]::Abs($fraction - $state.Drawn) -lt 0.0004) { return }
    $state.Drawn = $fraction
    $at = $state.Length * [Math]::Max(0.004, $fraction)
    $low = 0; $high = $state.Path.Count - 1
    while ($low -lt $high) {
        $middle = [int][Math]::Floor(($low + $high) / 2)
        if ($state.Path[$middle][2] -lt $at) { $low = $middle + 1 } else { $high = $middle }
    }
    $p = $state.Path[$low]
    $ui.BrushMove.X = $p[0]; $ui.BrushMove.Y = $p[1]
    $ui.Edge.X = $p[0]; $ui.Edge.Y = $p[1]
    # At the end nothing is held back, not even the round end of the line.
    $edge = $ui.Uncovered; if ($fraction -ge 0.999) { $edge = $null }
    if (-not [object]::ReferenceEquals($ui.Ink.Clip, $edge)) { $ui.Ink.Clip = $edge }
    # The tip has the color which is painted.
    $c = [Math]::Max(0.0, [Math]::Min(5.999, ($p[0] - 20) / 470 * 6))
    $k = $c - [Math]::Floor($c)
    $one = $state.Tints[[int][Math]::Floor($c)]
    $two = $state.Tints[[int][Math]::Floor($c) + 1]
    $ui.Tip.Color = [System.Windows.Media.Color]::FromRgb([byte]($one.R + ($two.R - $one.R) * $k), [byte]($one.G + ($two.G - $one.G) * $k), [byte]($one.B + ($two.B - $one.B) * $k))
    # The marks on the rulers follow the brush, as they follow the pointer in GIMP.
    $ui.MarkTop.X = $p[0]; $ui.MarkLeft.Y = $p[1]
}

function New-Drops {
    $r = $state.Random
    foreach ($hex in ($state.Colors + $state.Colors[1, 4, 6, 3, 0])) {
        $size = 3 + $r.NextDouble() * 7
        $dot = New-Object System.Windows.Shapes.Ellipse
        $dot.Width = $size; $dot.Height = $size; $dot.Opacity = 0
        $dot.Fill = New-Object System.Windows.Media.SolidColorBrush ([System.Windows.Media.ColorConverter]::ConvertFromString($hex))
        $angle = 2 * [Math]::PI * ($state.Drops.Count + $r.NextDouble() * 0.7) / 12
        $null = $ui.Paint.Children.Add($dot)
        $null = $state.Drops.Add(@{ El = $dot; Size = $size; X = [Math]::Cos($angle) * (86 + $r.Next(50)); Y = [Math]::Sin($angle) * (62 + $r.Next(18)) })
    }
}

# 0 before `From`, 1 from `From + Time` on, and fast at first in between
function Ease([double]$now, [double]$from, [double]$time) {
    $t = [Math]::Max(0.0, [Math]::Min(1.0, ($now - $from) / $time))
    return 1 - (1 - $t) * (1 - $t) * (1 - $t)
}

# Every frame: the bar and the brush ease toward their target. Once it is done, the finale.
function Step-Frame {
    try {
        $now = $state.Frame.Elapsed.TotalSeconds
        $dt = $now - $state.Last
        $state.Last = $now
        if ($dt -gt 0.05) { $dt = 0.05 }
        if ($dt -le 0) { return }

        if ($state.Shown -lt $state.Target) {
            # Progress comes in bursts. The bar and the brush follow it like on a damped spring:
            # they speed up and slow down gently, and never go back.
            $pull = 4.0; if ($state.Done -ge 0) { $pull = 7.0 }
            $state.Speed += ($pull * $pull * ($state.Target - $state.Shown) - 2 * $pull * $state.Speed) * $dt
            $state.Shown += $state.Speed * $dt
            if ($state.Target - $state.Shown -lt 0.0015) { $state.Shown = $state.Target; $state.Speed = 0.0 }
            $ui.Fill.Width = [Math]::Max(0.0, $ui.Track.ActualWidth * $state.Shown)
            $percent = [int][Math]::Floor($state.Shown * 100 + 0.0001)
            if ($percent -ne $state.Percent) { $state.Percent = $percent; $ui.Percent.Text = "$percent%" }
            Set-Stroke $state.Shown
        }
        if (-not $state.Finished) {
            # The hand which holds the brush is alive
            $ui.BrushTurn.Angle = [Math]::Sin($now * 2.3) * 3.5
            return
        }
        if ($state.Done -lt 0) { return }

        $t = $now - $state.Done
        # The brush leaves,
        $away = Ease $t 0.55 0.6
        $ui.Brush.Opacity = 1 - $away
        $ui.BrushLift.X = 30 * $away; $ui.BrushLift.Y = -46 * $away
        # the light runs over the paint,
        $sweep = [Math]::Max(0.0, [Math]::Min(1.0, ($t - 0.75) / 1.1))
        $ui.Gloss.Opacity = [Math]::Sin([Math]::PI * $sweep)
        $ui.GlossMove.X = -140 + 780 * $sweep
        # Wilber jumps out of it, with some drops of paint,
        $in = [Math]::Max(0.0, [Math]::Min(1.0, ($t - 1.25) / 0.55))
        if ($in -gt 0) {
            $back = $in - 1
            $scale = 1 + 2.7 * $back * $back * $back + 1.7 * $back * $back
            $ui.WilberSize.ScaleX = [Math]::Max(0.01, $scale); $ui.WilberSize.ScaleY = $ui.WilberSize.ScaleX
            $ui.Wilber.Opacity = [Math]::Min(1.0, $in * 3)
            $fly = Ease $t 1.3 0.7
            foreach ($d in $state.Drops) {
                $d.El.Opacity = [Math]::Min(1.0, $in * 4)
                [System.Windows.Controls.Canvas]::SetLeft($d.El, 254 + $d.X * $fly - $d.Size / 2)
                [System.Windows.Controls.Canvas]::SetTop($d.El, 94 + $d.Y * $fly - $d.Size / 2)
            }
        }
        # and is selected. He blinks now and then.
        $ui.Ants.Opacity = Ease $t 1.95 0.3
        $ui.AntsDark.StrokeDashOffset = -$t * 7
        $blink = ($t - 3.0) % 4.2
        $open = 1.0
        if ($t -gt 3.0 -and $blink -lt 0.24) { $open = [Math]::Abs($blink - 0.12) / 0.12 }
        $ui.EyesOpen.ScaleY = [Math]::Max(0.08, $open)
    } catch {}
}

# The end of the install, in the window: the bar full (or the reason it is not), the buttons.
function Show-End([string]$title, [string]$status, [string]$detail, [bool]$celebrate) {
    $state.Finished = $true
    if (-not $ui) { return }
    try {
    if ($celebrate) {
        $state.Target = 1.0
        $state.Done = $state.Frame.Elapsed.TotalSeconds
    } else {
        $ui.Fill.Background = New-Object System.Windows.Media.SolidColorBrush ([System.Windows.Media.ColorConverter]::ConvertFromString('#C9474C'))
        $ui.Percent.Text = ''
    }
    $ui.Shine.Visibility = 'Collapsed'
    $ui.Title.Text = $title
    $ui.Status.Text = $status
    $ui.Detail.Text = $detail
    $ui.Subtitle.Text = ''
    $ui.MinButton.Visibility = 'Collapsed'
    $ui.OpenButton.Visibility = 'Visible'
    $ui.CloseButton.Visibility = 'Visible'
    # Enter opens, Esc closes; only now, so neither does anything while the update installs.
    $ui.OpenButton.IsDefault = $true
    $ui.CloseButton.IsCancel = $true
    Bring-Forward
    $null = $ui.OpenButton.Focus()
    } catch {}
}

function Get-Running {
    Get-Process -Name ([System.IO.Path]::GetFileNameWithoutExtension($exe)) -ErrorAction SilentlyContinue |
        Where-Object { $_.Path -eq $exe }
}

# Waits for Open GIMPCraft or Close. GIMP opened some other way (Start menu, an image) counts as
# Open. Returns $true when GIMP is (to be) running.
function Wait-Choice {
    if (-not $ui) { return $false }
    $tick = 0
    while (-not $state.Action) {
        Pump 120
        $tick++
        if ($tick % 5 -eq 0) {
            # This install's own exe only, not another GIMP that has the same name.
            $mine = Get-Running
            if ($mine) { $state.Action = 'running' }
        }
    }
    $action = $state.Action
    try { [System.Windows.Media.CompositionTarget]::remove_Rendering($state.Renderer) } catch {}
    try { $ui.Window.Hide(); $ui.Window.Close() } catch {}
    if ($action -eq 'open') {
        # Started from here, not by the installer (which may run as administrator): GIMP runs at
        # the normal level, so drag and drop from File Explorer works.
        Start-Process -FilePath $exe
        return $true
    }
    return ($action -eq 'running')
}

# The new copy has to say it started (the marker it writes 8 s in). If it is gone without saying
# so, the kept version is copied back and started.
function Watch-NewCopy {
    $seen = $false
    for ($i = 0; $i -lt 60; $i++) {
        if (Test-Path -LiteralPath $marker) { return }
        if (Get-Running) { $seen = $true }
        elseif ($seen) { break }
        Start-Sleep -Seconds 1
    }
    if (Test-Path -LiteralPath $marker) { return }
    # Still running but slow to say so: leave it. Only a copy that is gone is rolled back.
    if (Get-Running) { return }
    if (Test-Path -LiteralPath $previous) {
        try {
            $copyArgs = '"' + $previous + '" "' + $installDir + '" /MIR /R:1 /W:1 /NFL /NDL /NJH /NJS /NP'
            $options = @{ FilePath = $robocopy; ArgumentList = $copyArgs; Wait = $true; WindowStyle = 'Hidden' }
            if ($forEverybody) { $options.Verb = 'RunAs' }
            Start-Process @options -ErrorAction Stop
            Find-Exe
            Set-Result 'rolledback'
            Start-Process -FilePath $exe
        } catch {}
    }
}

try {
    if ($NoWindow) { throw 'no window' }
    Add-Type -AssemblyName PresentationFramework, PresentationCore, WindowsBase, System.Drawing -ErrorAction Stop
    [xml]$xaml = @'
<Window xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
        xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml"
        Width="572" Height="436" WindowStyle="None" AllowsTransparency="True" Background="Transparent"
        ResizeMode="NoResize" WindowStartupLocation="CenterScreen" ShowInTaskbar="True"
        FontFamily="Segoe UI" UseLayoutRounding="True" SnapsToDevicePixels="True"
        TextOptions.TextFormattingMode="Display">
  <!-- The colors are the ones of themes/GIMPCraft/gimp-gray.css -->
  <Window.Resources>
    <Style x:Key="GimpButton" TargetType="Button">
      <Setter Property="Foreground" Value="#E0E0E0"/>
      <Setter Property="Background" Value="#5D5D5D"/>
      <Setter Property="BorderBrush" Value="#383838"/>
      <Setter Property="FontSize" Value="12.5"/>
      <Setter Property="Padding" Value="18,6"/>
      <Setter Property="Margin" Value="8,0,0,0"/>
      <Setter Property="FocusVisualStyle" Value="{x:Null}"/>
      <Setter Property="Template">
        <Setter.Value>
          <ControlTemplate TargetType="Button">
            <Border x:Name="Bg" Background="{TemplateBinding Background}" CornerRadius="3" BorderThickness="1"
                    BorderBrush="{TemplateBinding BorderBrush}" Padding="{TemplateBinding Padding}">
              <ContentPresenter HorizontalAlignment="Center" VerticalAlignment="Center"/>
            </Border>
            <ControlTemplate.Triggers>
              <Trigger Property="IsMouseOver" Value="True"><Setter TargetName="Bg" Property="Opacity" Value="0.88"/></Trigger>
              <Trigger Property="IsPressed" Value="True"><Setter TargetName="Bg" Property="Opacity" Value="0.7"/></Trigger>
            </ControlTemplate.Triggers>
          </ControlTemplate>
        </Setter.Value>
      </Setter>
    </Style>
    <LinearGradientBrush x:Key="Gloss" MappingMode="Absolute" StartPoint="0,0" EndPoint="120,40">
      <LinearGradientBrush.Transform><TranslateTransform X="-140"/></LinearGradientBrush.Transform>
      <GradientStop Color="#00FFFFFF" Offset="0"/>
      <GradientStop Color="#B8FFFFFF" Offset="0.5"/>
      <GradientStop Color="#00FFFFFF" Offset="1"/>
    </LinearGradientBrush>
    <!-- What is transparent, the way GIMP shows it -->
    <DrawingBrush x:Key="Checks" TileMode="Tile" Viewport="0,0,16,16" ViewportUnits="Absolute">
      <DrawingBrush.Drawing>
        <DrawingGroup>
          <GeometryDrawing Brush="#9A9A9A" Geometry="M0,0 H16 V16 H0 z"/>
          <GeometryDrawing Brush="#686868" Geometry="M0,0 H8 V8 H0 z M8,8 H16 V16 H8 z"/>
        </DrawingGroup>
      </DrawingBrush.Drawing>
    </DrawingBrush>
    <!-- From app/widgets/gimpcairo-wilber.c -->
    <PathGeometry x:Key="WilberShape" FillRule="Nonzero" Figures="M 509.72445,438.68864 C 501.47706,469.77945 464.95038,491.54566 431.85915,497.74874 C 438.5216,503.01688 442.87782,511.227 442.87782,520.37375 C 442.87783,536.24746 429.95607,549.0223 414.08235,549.0223 C 398.20863,549.0223 385.28688,536.24746 385.28688,520.37375 C 385.28688,511.52403 389.27666,503.61286 395.57098,498.3364 C 359.36952,495.90384 343.70976,463.95812 343.70975,463.95814 L 342.68134,509.64891 C 342.68134,514.35021 342.08391,519.96098 340.18378,528.3072 C 339.84664,527.80364 339.51399,527.33515 339.15537,526.83804 C 330.25511,514.5011 317.25269,507.81431 306.39317,508.76741 C 302.77334,509.08511 299.47017,510.33348 296.54982,512.4403 C 284.86847,520.86757 284.97665,540.94721 296.84366,557.3965 C 306.96274,571.42287 322.32232,578.25612 333.8664,574.73254 C 391.94635,615.17624 532.16931,642.41915 509.72445,438.68864 z"/>
  </Window.Resources>
  <Grid>
  <!-- The shadow has a layer of its own, so the animation never redraws it. -->
  <Border CornerRadius="6" Margin="16" Background="#525252">
    <Border.Effect>
      <DropShadowEffect BlurRadius="24" ShadowDepth="4" Opacity="0.5" Color="#000000"/>
    </Border.Effect>
  </Border>
  <Border x:Name="Card" CornerRadius="6" BorderThickness="1" BorderBrush="#383838" Margin="16" Background="#525252">
    <Grid>
      <Grid.RowDefinitions>
        <RowDefinition Height="31"/>
        <RowDefinition Height="14"/>
        <RowDefinition Height="188"/>
        <RowDefinition Height="26"/>
        <RowDefinition Height="*"/>
      </Grid.RowDefinitions>
      <!-- Title bar -->
      <StackPanel Orientation="Horizontal" VerticalAlignment="Center" Margin="9,0,0,0">
        <Image x:Name="Logo" Width="17" Height="17" RenderOptions.BitmapScalingMode="HighQuality"/>
        <TextBlock x:Name="Caption" FontSize="12.5" Foreground="#E0E0E0" Margin="8,0,0,0" VerticalAlignment="Center"/>
      </StackPanel>
      <Button x:Name="MinButton" Content="&#x2013;" HorizontalAlignment="Right" Width="40" FontSize="13" Foreground="#E0E0E0"
              FocusVisualStyle="{x:Null}">
        <Button.Template>
          <ControlTemplate TargetType="Button">
            <Border x:Name="Bg" Background="Transparent" CornerRadius="0,5,0,0">
              <ContentPresenter HorizontalAlignment="Center" VerticalAlignment="Center"/>
            </Border>
            <ControlTemplate.Triggers>
              <Trigger Property="IsMouseOver" Value="True"><Setter TargetName="Bg" Property="Background" Value="#606060"/></Trigger>
            </ControlTemplate.Triggers>
          </ControlTemplate>
        </Button.Template>
      </Button>
      <!-- Rulers -->
      <Border Grid.Row="1" Background="#424242">
        <Canvas x:Name="RulerTop" Margin="15,0,0,0" ClipToBounds="True">
          <Path Data="M-4,8 H4 L0,14 z" Fill="#E0E0E0"><Path.RenderTransform><TranslateTransform x:Name="MarkTop"/></Path.RenderTransform></Path>
        </Canvas>
      </Border>
      <Border Grid.Row="2" Background="#272727">
        <Grid>
          <Canvas x:Name="RulerLeft" Width="15" HorizontalAlignment="Left" Background="#424242" ClipToBounds="True">
            <Path Data="M8,-4 V4 L14,0 z" Fill="#E0E0E0"><Path.RenderTransform><TranslateTransform x:Name="MarkLeft"/></Path.RenderTransform></Path>
          </Canvas>
          <!-- The image. In its middle Wilber, whose place is 254, 94 -->
          <Border Margin="25,10,10,10" Background="{StaticResource Checks}"/>
          <Canvas Margin="15,0,0,0" ClipToBounds="True" IsHitTestVisible="False">
            <Canvas x:Name="Paint"/>
            <Canvas x:Name="Wilber" Opacity="0">
              <Canvas.RenderTransform>
                <TransformGroup>
                  <TranslateTransform X="-400" Y="-521"/>
                  <ScaleTransform ScaleX="0.86" ScaleY="0.86"/>
                  <ScaleTransform x:Name="WilberSize" ScaleX="0.01" ScaleY="0.01"/>
                  <TranslateTransform X="254" Y="94"/>
                </TransformGroup>
              </Canvas.RenderTransform>
              <Path Data="{StaticResource WilberShape}" Fill="#837664"/>
              <Path x:Name="Nose" Fill="#1A1A1A" Data="M 296.55,512.44 C 284.87,520.87 284.98,540.95 296.84,557.4 C 306.96,571.42 322.32,578.26 333.87,574.73 C 344,566 346,541 339.16,526.84 C 330.26,514.5 317.25,507.81 306.39,508.77 C 302.77,509.09 299.47,510.33 296.55,512.44 z"/>
              <Ellipse Canvas.Left="297" Canvas.Top="517" Width="16" Height="19" Fill="#CFCFCF"/>
              <!-- The brush he always has in his mouth -->
              <Canvas>
                <Canvas.RenderTransform>
                  <TransformGroup><RotateTransform Angle="-62"/><TranslateTransform X="450" Y="567"/></TransformGroup>
                </Canvas.RenderTransform>
                <Path Data="M-4,-22 L4,-22 L4.5,26 L-4.5,26 z" Fill="#F28A24"/>
                <Path Data="M-4.8,24 L4.8,24 L5.4,36 L-5.4,36 z" Fill="#D8D8D8"/>
                <Path Data="M-5.4,36 L5.4,36 C9,46 4,52 0,60 C-4,52 -9,46 -5.4,36 z" Fill="#1A1A1A"/>
              </Canvas>
              <Path Stroke="#1A1A1A" StrokeThickness="5" StrokeStartLineCap="Round" StrokeEndLineCap="Round" Data="M 372,572 C 408,583 440,578 456,562"/>
              <Canvas>
                <Canvas.RenderTransform><ScaleTransform x:Name="EyesOpen" CenterY="521"/></Canvas.RenderTransform>
                <Ellipse Canvas.Left="342" Canvas.Top="499" Width="43" Height="43" Fill="#FFFFFF"/>
                <Ellipse Canvas.Left="385" Canvas.Top="491" Width="58" Height="58" Fill="#FFFFFF"/>
                <Ellipse Canvas.Left="359" Canvas.Top="513" Width="18" Height="18" Fill="#1A1A1A"/>
                <Ellipse Canvas.Left="405" Canvas.Top="509" Width="26" Height="26" Fill="#1A1A1A"/>
                <Ellipse Canvas.Left="368" Canvas.Top="515" Width="6" Height="6" Fill="#FFFFFF"/>
                <Ellipse Canvas.Left="419" Canvas.Top="512" Width="8" Height="8" Fill="#FFFFFF"/>
              </Canvas>
              <Canvas x:Name="Ants" Opacity="0">
                <Path x:Name="AntsLight" Stroke="#FFFFFF" StrokeThickness="2.4"/>
                <Path x:Name="AntsDark" Stroke="#000000" StrokeThickness="2.4" StrokeDashArray="3.2,3.2"/>
              </Canvas>
            </Canvas>
            <Canvas x:Name="Brush">
              <Canvas.RenderTransform>
                <TransformGroup>
                  <RotateTransform x:Name="BrushTurn"/>
                  <TranslateTransform x:Name="BrushLift"/>
                  <TranslateTransform x:Name="BrushMove"/>
                </TransformGroup>
              </Canvas.RenderTransform>
              <Canvas>
                <Canvas.RenderTransform><RotateTransform Angle="38"/></Canvas.RenderTransform>
                <Path Data="M0,8 C-13,-2 -15,-16 -9,-30 L9,-30 C15,-16 13,-2 0,8 z" Fill="#2B2320"/>
                <Path Data="M0,8 C-13,-2 -14,-9 -13,-14 C-6,-8 6,-10 13,-15 C14,-8 12,-1 0,8 z">
                  <Path.Fill><SolidColorBrush x:Name="Tip" Color="#7A4BD8"/></Path.Fill>
                </Path>
                <Path Data="M-9,-29 L-7.5,-56 L7.5,-56 L9,-29 z" Stroke="#6A6A6A" StrokeThickness="0.6">
                  <Path.Fill>
                    <LinearGradientBrush StartPoint="0,0" EndPoint="1,0">
                      <GradientStop Color="#8C8C8C" Offset="0"/>
                      <GradientStop Color="#F2F2F2" Offset="0.35"/>
                      <GradientStop Color="#7A7A7A" Offset="1"/>
                    </LinearGradientBrush>
                  </Path.Fill>
                </Path>
                <Path Data="M-7.5,-56 C-11,-84 -5,-120 -2.5,-168 L2.5,-168 C5,-120 11,-84 7.5,-56 z">
                  <Path.Fill>
                    <LinearGradientBrush StartPoint="0,0" EndPoint="1,0">
                      <GradientStop Color="#B45A12" Offset="0"/>
                      <GradientStop Color="#FFA43C" Offset="0.4"/>
                      <GradientStop Color="#A84F0C" Offset="1"/>
                    </LinearGradientBrush>
                  </Path.Fill>
                </Path>
              </Canvas>
            </Canvas>
          </Canvas>
        </Grid>
      </Border>
      <!-- Status bar -->
      <Border Grid.Row="3" BorderBrush="#3E3E3E" BorderThickness="0,1,0,1">
        <Grid Margin="10,0,10,0">
          <TextBlock x:Name="Percent" Width="36" HorizontalAlignment="Left" VerticalAlignment="Center" FontSize="12" Foreground="#E0E0E0"/>
          <Border x:Name="Track" Margin="42,0,0,0" Height="8" CornerRadius="2" Background="#383838">
            <Border x:Name="Fill" HorizontalAlignment="Left" Width="0" CornerRadius="2" ClipToBounds="True" Background="#2680EB">
              <Rectangle x:Name="Shine">
                <Rectangle.Fill>
                  <LinearGradientBrush StartPoint="0,0" EndPoint="1,0">
                    <LinearGradientBrush.RelativeTransform>
                      <TranslateTransform X="-1"/>
                    </LinearGradientBrush.RelativeTransform>
                    <GradientStop Color="#00FFFFFF" Offset="0.25"/>
                    <GradientStop Color="#66FFFFFF" Offset="0.5"/>
                    <GradientStop Color="#00FFFFFF" Offset="0.75"/>
                  </LinearGradientBrush>
                </Rectangle.Fill>
                <Rectangle.Triggers>
                  <EventTrigger RoutedEvent="FrameworkElement.Loaded">
                    <BeginStoryboard>
                      <Storyboard RepeatBehavior="Forever">
                        <DoubleAnimation Storyboard.TargetProperty="(Rectangle.Fill).(Brush.RelativeTransform).(TranslateTransform.X)"
                                         From="-1" To="1" Duration="0:0:1.8"/>
                      </Storyboard>
                    </BeginStoryboard>
                  </EventTrigger>
                </Rectangle.Triggers>
              </Rectangle>
            </Border>
          </Border>
        </Grid>
      </Border>
      <Grid Grid.Row="4" Margin="16,12,16,14">
        <StackPanel>
          <TextBlock x:Name="Title" FontSize="17" FontWeight="SemiBold" Foreground="#F0F0F0" TextTrimming="CharacterEllipsis"/>
          <TextBlock x:Name="Subtitle" Visibility="Collapsed"/>
          <TextBlock x:Name="Status" FontSize="12.5" Foreground="#E0E0E0" TextTrimming="CharacterEllipsis" Margin="0,5,0,0"/>
          <TextBlock x:Name="Detail" FontSize="12" Foreground="#C4C4C4" TextWrapping="Wrap" Margin="0,3,0,0"/>
        </StackPanel>
        <StackPanel Orientation="Horizontal" HorizontalAlignment="Right" VerticalAlignment="Bottom">
          <Button x:Name="CloseButton" Style="{StaticResource GimpButton}" Visibility="Collapsed"/>
          <Button x:Name="OpenButton" Style="{StaticResource GimpButton}" Visibility="Collapsed" Foreground="#FFFFFF"
                  Background="#2680EB" BorderBrush="#1B62B8"/>
        </StackPanel>
      </Grid>
    </Grid>
  </Border>
  </Grid>
</Window>
'@
    $window = [System.Windows.Markup.XamlReader]::Load((New-Object System.Xml.XmlNodeReader $xaml))
    $ui = @{ Window = $window }
    foreach ($name in 'Card', 'MinButton', 'Logo', 'Caption', 'Title', 'Subtitle', 'Status', 'Percent',
                      'Track', 'Fill', 'Shine', 'Detail', 'CloseButton', 'OpenButton', 'Paint', 'RulerTop',
                      'RulerLeft', 'MarkTop', 'MarkLeft', 'Brush', 'BrushMove', 'BrushLift', 'BrushTurn',
                      'Wilber', 'WilberSize', 'EyesOpen', 'Ants', 'AntsLight', 'AntsDark', 'Tip') {
        $ui[$name] = $window.FindName($name)
    }
    $window.Title = $text.Title
    $ui.Caption.Text = $text.Title
    $ui.Title.Text = $text.Subtitle
    $ui.Status.Text = $text.Closing
    $ui.Percent.Text = '0%'
    $ui.OpenButton.Content = $text.Open
    $ui.CloseButton.Content = $text.Close
    $ui.MinButton.ToolTip = $text.Minimize
    try {
        $image = New-Object System.Windows.Media.Imaging.BitmapImage
        $image.BeginInit()
        $image.CacheOption = [System.Windows.Media.Imaging.BitmapCacheOption]::OnLoad
        $stream = New-Object System.IO.MemoryStream
        ([System.Drawing.Icon]::ExtractAssociatedIcon($exe)).ToBitmap().Save($stream, [System.Drawing.Imaging.ImageFormat]::Png)
        $stream.Position = 0
        $image.StreamSource = $stream
        $image.EndInit()
        $ui.Logo.Source = $image
        $window.Icon = $image
    } catch {}
    # The rulers: a mark every 10 pixels, longer ones and numbers every 50
    $marks = New-Object System.Text.StringBuilder
    for ($i = 0; $i -lt 508; $i += 10) {
        $from = 10; if ($i % 50 -eq 0) { $from = 0 }
        $null = $marks.Append("M$i.5,$from V14 ")
        if ($i % 50 -eq 0) {
            $number = New-Object System.Windows.Controls.TextBlock
            $number.Text = [string]($i * 2); $number.FontSize = 8
            $number.Foreground = $ui.Percent.Foreground; $number.Opacity = 0.65
            [System.Windows.Controls.Canvas]::SetLeft($number, $i + 3); [System.Windows.Controls.Canvas]::SetTop($number, -1)
            $null = $ui.RulerTop.Children.Add($number)
        }
    }
    $side = New-Object System.Text.StringBuilder
    for ($i = 0; $i -lt 188; $i += 10) {
        $from = 10; if ($i % 50 -eq 0) { $from = 0 }
        $null = $side.Append("M$from,$i.5 H14 ")
    }
    foreach ($ruler in @(@($ui.RulerTop, $marks), @($ui.RulerLeft, $side))) {
        $path = New-Object System.Windows.Shapes.Path
        $path.Data = [System.Windows.Media.Geometry]::Parse($ruler[1].ToString())
        $path.Stroke = $ui.Percent.Foreground; $path.StrokeThickness = 1; $path.Opacity = 0.4
        $null = $ruler[0].Children.Add($path)
    }
    $ui.GlossBrush = $window.FindResource('Gloss').Clone()
    $ui.GlossMove = $ui.GlossBrush.Transform
    # One selection around all of Wilber, not one for each of his parts
    $outline = $window.FindResource('WilberShape')
    foreach ($part in 'M342,520.5 a21.5,21.5 0 1 0 43,0 a21.5,21.5 0 1 0 -43,0 z',
                      'M385,520 a29,29 0 1 0 58,0 a29,29 0 1 0 -58,0 z',
                      'M345,535 H440 V560 H345 z', 'M415,503 H449 V545 H415 z',
                      $window.FindName('Nose').Data.ToString([System.Globalization.CultureInfo]::InvariantCulture)) {
        $outline = [System.Windows.Media.Geometry]::Combine($outline, [System.Windows.Media.Geometry]::Parse($part), 'Union', $null, 0.1, 'Absolute')
    }
    $ui.AntsLight.Data = $outline
    $ui.AntsDark.Data = $outline
    New-StrokePath
    New-Strokes
    New-Drops
    Set-Stroke 0.0

    $ui.Card.Add_MouseLeftButtonDown({ param($s, $e) try { [System.Windows.Window]::GetWindow($s).DragMove() } catch {} })
    $ui.MinButton.Add_Click({ param($s, $e) [System.Windows.Window]::GetWindow($s).WindowState = 'Minimized' })
    $ui.OpenButton.Add_Click({ $state.Action = 'open' })
    $ui.CloseButton.Add_Click({ $state.Action = 'close' })
    # Closing the window in the middle of the install would leave nobody to report how it went:
    # it goes to the taskbar instead. Once the install is over, closing is the same as Close.
    $window.Add_Closing({
        param($s, $e)
        if ($state.Finished) { if (-not $state.Action) { $state.Action = 'close' } }
        else { $e.Cancel = $true; $s.WindowState = 'Minimized' }
    })
    $state.Renderer = [System.EventHandler]{ param($s, $e) Step-Frame }
    [System.Windows.Media.CompositionTarget]::add_Rendering($state.Renderer)
    $window.Show()
    Bring-Forward
    try { [System.IO.File]::WriteAllText($windowMarker, [string]$PID) } catch {}
} catch {
    $ui = $null
}

# ---- 1. GIMP closes ---------------------------------------------------------------------------
Set-Step 0.0 0.04 3 $text.Closing ''
while (Get-Process -Id $processId -ErrorAction SilentlyContinue) {
    Pump 200
    Set-Fraction 0
}

# ---- 2. Keep the version being replaced, so a copy that will not start can be put back --------
$total = 0
try {
    foreach ($f in [System.IO.Directory]::EnumerateFiles($installDir, '*', 'AllDirectories')) {
        $total++
        if ($total % 250 -eq 0) { Pump 1 }
    }
} catch {}
if ($total -lt 1) { $total = 1 }
Set-Step 0.04 0.30 ([Math]::Max(4, $total / 900)) $text.Backup $text.BackupDetail
Remove-Item -LiteralPath $copyLog -Force -ErrorAction SilentlyContinue
$copyWatch = @{ Path = $copyLog; Offset = 0; Carry = ''; Count = 0; Pattern = "`n" }
try {
    $copyArgs = '"' + $installDir + '" "' + $previous + '" /MIR /R:1 /W:1 /V /FP /NDL /NJH /NJS /NP /NC /NS /LOG:"' + $copyLog + '"'
    $copy = Start-Process -FilePath $robocopy -ArgumentList $copyArgs -WindowStyle Hidden -PassThru -ErrorAction Stop
    while (-not $copy.HasExited) {
        Pump 150
        Read-Log $copyWatch
        Set-Fraction ($copyWatch.Count / $total)
    }
} catch {}
Remove-Item -LiteralPath $copyLog -Force -ErrorAction SilentlyContinue
Remove-Item -LiteralPath $marker -Force -ErrorAction SilentlyContinue

# ---- 3. The installer (the Windows permission prompt first, if it needs one) -------------------
# The file was checked when it was downloaded, but that may be days ago.
$sha256 = ''
# Not with Get-FileHash: Windows PowerShell does not find it when GIMP was started from the newer
# PowerShell, whose modules it is then given.
try {
    $stream = [System.IO.File]::OpenRead($installer)
    try {
        $hasher = [System.Security.Cryptography.SHA256]::Create()
        # A piece at a time: hashing the whole installer at once froze the window.
        $buffer = New-Object byte[] 4194304
        while (($read = $stream.Read($buffer, 0, $buffer.Length)) -gt 0) {
            $null = $hasher.TransformBlock($buffer, 0, $read, $null, 0)
            Pump 1
        }
        $null = $hasher.TransformFinalBlock($buffer, 0, 0)
        $sha256 = [System.BitConverter]::ToString($hasher.Hash).Replace('-', '')
    } finally { $stream.Dispose() }
} catch {}
if ($sha256 -ne $config.sha256) {
    Set-Result 'failed:changed'
    Remove-Item -LiteralPath $installer -Force -ErrorAction SilentlyContinue
    Show-End $text.FailedTitle $text.Failed $text.FailedStartDetail $false
    Remove-Item -LiteralPath $running -Force -ErrorAction SilentlyContinue
    $null = Wait-Choice
    exit 1
}
if ($forEverybody) { Set-Step 0.30 0.32 2 $text.Permission $text.PermissionDetail }
Bring-Forward
Pump 60
Remove-Item -LiteralPath $setupLog -Force -ErrorAction SilentlyContinue
$setupArgs = @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', ('/LOG="' + $setupLog + '"'))
$options = @{ FilePath = $installer; PassThru = $true }
if ($forEverybody) {
    $setupArgs += '/ALLUSERS'
    $options.Verb = 'RunAs'
} else {
    $setupArgs += '/CURRENTUSER'
}
$options.ArgumentList = $setupArgs
$code = 0
try {
    $setup = Start-Process @options -ErrorAction Stop
    $null = $setup.Handle
    Set-Step 0.32 0.97 ([Math]::Max(8, $total / 250)) $text.Installing $text.InstallingDetail
    $setupWatch = @{ Path = $setupLog; Offset = 0; Carry = ''; Count = 0; Pattern = 'Dest filename:' }
    while (-not $setup.HasExited) {
        Pump 150
        Read-Log $setupWatch
        Set-Fraction ($setupWatch.Count / $total)
    }
    $setup.WaitForExit()
    if ($setup.ExitCode -ne $null) { $code = $setup.ExitCode }
} catch {
    # 1223: the Windows permission prompt was declined.
    $native = 0
    if ($_.Exception.InnerException -is [System.ComponentModel.Win32Exception]) {
        $native = $_.Exception.InnerException.NativeErrorCode
    }
    if ($native -eq 1223 -or $_.Exception.Message -match 'cancel') {
        Set-Result 'cancelled'
        Show-End $text.CancelledTitle $text.Cancelled $text.CancelledDetail $false
    } else {
        Set-Result 'failed:start'
        Show-End $text.FailedTitle $text.Failed $text.FailedStartDetail $false
    }
    Remove-Item -LiteralPath $running -Force -ErrorAction SilentlyContinue
    $null = Wait-Choice
    exit 1
}
Remove-Item -LiteralPath $setupLog -Force -ErrorAction SilentlyContinue
if ($code -ne 0) {
    Set-Result ('failed:' + $code)
    Show-End $text.FailedTitle $text.Failed ($text.FailedDetail.Replace('{code}', [string]$code)) $false
    Remove-Item -LiteralPath $running -Force -ErrorAction SilentlyContinue
    $null = Wait-Choice
    exit 1
}
Set-Result 'ok'
Find-Exe
# Installed: the copy started from here on is the new one, not a start to hold back.
Remove-Item -LiteralPath $running -Force -ErrorAction SilentlyContinue
Remove-Item -LiteralPath $installer -Force -ErrorAction SilentlyContinue

# ---- 4. Done: Wilber and Open GIMPCraft -------------------------------------------------------
if ($ui) {
    Remove-Item -LiteralPath $relaunchRequest -Force -ErrorAction SilentlyContinue
    Show-End $text.DoneTitle $text.Done $text.DoneDetail $true
    if (Wait-Choice) { Watch-NewCopy }
    exit 0
}
# Without the window, GIMP is only started if that was asked for: by "Restart and Update Now", or
# by opening GIMP meanwhile.
if ($config.relaunch -or (Test-Path -LiteralPath $relaunchRequest)) {
    Remove-Item -LiteralPath $relaunchRequest -Force -ErrorAction SilentlyContinue
    Start-Process -FilePath $exe
    Watch-NewCopy
}
} finally {
    Remove-Item -LiteralPath $running -Force -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $windowMarker -Force -ErrorAction SilentlyContinue
}
