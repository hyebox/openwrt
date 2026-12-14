using System.IO.Ports;
using System.Management;
using System.Threading.Channels;
using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;

var builder = Host.CreateApplicationBuilder(args);
builder.Services.AddWindowsService(options =>
{
    options.ServiceName = "DellBrightnessBridge";
});
builder.Services.AddHostedService<BridgeWorker>();
await builder.Build().RunAsync();

internal sealed class BridgeWorker : BackgroundService
{
    private const string PortName = "COM5";
    private const int BaudRate = 9600;
    private readonly ILogger<BridgeWorker> _logger;
    private readonly Channel<int> _requests = Channel.CreateBounded<int>(
        new BoundedChannelOptions(1)
        {
            FullMode = BoundedChannelFullMode.DropOldest,
            SingleReader = true,
            SingleWriter = false
        });

    private ManagementEventWatcher? _brightnessWatcher;
    private int? _lastPolledBrightness;

    public BridgeWorker(ILogger<BridgeWorker> logger) => _logger = logger;

    protected override async Task ExecuteAsync(CancellationToken stoppingToken)
    {
        _logger.LogInformation("Dell Brightness Bridge starting. Serial port {Port}, {Baud} 8N1.",
            PortName, BaudRate);

        StartWmiEventWatcher();

        // Establish a baseline without changing the display at service startup.
        _lastPolledBrightness = ReadWindowsBrightness();
        if (_lastPolledBrightness.HasValue)
            _logger.LogInformation("Initial Windows brightness baseline: {Brightness}%.", _lastPolledBrightness);

        var pollTask = PollWindowsBrightnessAsync(stoppingToken);
        var serialTask = ProcessRequestsAsync(stoppingToken);

        await Task.WhenAll(pollTask, serialTask);
    }

    private void StartWmiEventWatcher()
    {
        try
        {
            var scope = new ManagementScope(@"\\.\root\wmi");
            scope.Connect();
            _brightnessWatcher = new ManagementEventWatcher(
                scope,
                new WqlEventQuery("SELECT * FROM WmiMonitorBrightnessEvent"));

            _brightnessWatcher.EventArrived += (_, e) =>
            {
                try
                {
                    var raw = e.NewEvent.Properties["Brightness"]?.Value;
                    if (raw is null) return;
                    var value = Convert.ToInt32(raw);
                    QueueBrightness(value, "WMI event");
                }
                catch (Exception ex)
                {
                    _logger.LogWarning(ex, "Could not parse WmiMonitorBrightnessEvent.");
                }
            };

            _brightnessWatcher.Start();
            _logger.LogInformation("Subscribed to root\\wmi WmiMonitorBrightnessEvent.");
        }
        catch (Exception ex)
        {
            _logger.LogWarning(ex, "WMI brightness event subscription unavailable; polling remains enabled.");
            _brightnessWatcher?.Dispose();
            _brightnessWatcher = null;
        }
    }

    private async Task PollWindowsBrightnessAsync(CancellationToken token)
    {
        using var timer = new PeriodicTimer(TimeSpan.FromMilliseconds(750));
        while (await timer.WaitForNextTickAsync(token))
        {
            var value = ReadWindowsBrightness();
            if (!value.HasValue) continue;

            if (_lastPolledBrightness is null)
            {
                _lastPolledBrightness = value;
                continue;
            }

            if (value.Value != _lastPolledBrightness.Value)
            {
                _lastPolledBrightness = value;
                QueueBrightness(value.Value, "WMI poll");
            }
        }
    }

    private int? ReadWindowsBrightness()
    {
        try
        {
            using var searcher = new ManagementObjectSearcher(
                @"root\wmi",
                "SELECT Active, CurrentBrightness FROM WmiMonitorBrightness");
            foreach (ManagementObject item in searcher.Get())
            {
                using (item)
                {
                    if (item["Active"] is bool active && !active) continue;
                    if (item["CurrentBrightness"] is null) continue;
                    var value = Convert.ToInt32(item["CurrentBrightness"]);
                    if (value is >= 0 and <= 100) return value;
                }
            }
        }
        catch (Exception ex)
        {
            _logger.LogDebug(ex, "Could not poll WmiMonitorBrightness.");
        }

        return null;
    }

    private void QueueBrightness(int value, string source)
    {
        if (value is < 0 or > 100)
        {
            _logger.LogWarning("Ignoring out-of-range brightness {Brightness} from {Source}.", value, source);
            return;
        }

        _logger.LogInformation("Windows brightness change detected: {Brightness}% ({Source}).", value, source);
        _requests.Writer.TryWrite(value);
    }

    private async Task ProcessRequestsAsync(CancellationToken token)
    {
        await foreach (var brightness in _requests.Reader.ReadAllAsync(token))
        {
            try
            {
                ApplyBrightness(brightness);
            }
            catch (Exception ex)
            {
                _logger.LogError(ex, "Failed to apply brightness {Brightness}% to Dell controller.", brightness);
            }
        }
    }

    private void ApplyBrightness(int brightness)
    {
        using var port = new SerialPort(PortName, BaudRate, Parity.None, 8, StopBits.One)
        {
            Handshake = Handshake.None,
            DtrEnable = false,
            RtsEnable = false,
            ReadTimeout = 1800,
            WriteTimeout = 1800
        };

        port.Open();
        port.DiscardInBuffer();

        // Dell AIO protocol: 8A 0B value checksum.
        // checksum = (sum of the first three transmitted bytes) XOR FF.
        var value = (byte)brightness;
        var checksum = (byte)(((0x8A + 0x0B + value) & 0xFF) ^ 0xFF);
        byte[] setFrame = [0x8A, 0x0B, value, checksum];

        port.Write(setFrame, 0, setFrame.Length);
        var ack = ReadExact(port, 3);
        if (!ack.SequenceEqual(new byte[] { 0x03, 0x0B, 0xF1 }))
        {
            _logger.LogWarning("Unexpected Dell set acknowledgement: {Ack}.",
                Convert.ToHexString(ack));
            return;
        }

        // Read back the controller's actual brightness.
        port.DiscardInBuffer();
        byte[] readFrame = [0x6A, 0x0C, 0x89];
        port.Write(readFrame, 0, readFrame.Length);
        var response = ReadExact(port, 4);

        var expectedChecksum = (byte)((response[0] + response[1] + response[2]) ^ 0xFF);
        if (response[0] != 0x04 || response[1] != 0x0C ||
            response[2] > 100 || response[3] != expectedChecksum)
        {
            _logger.LogWarning("Invalid Dell brightness read-back frame: {Response}.",
                Convert.ToHexString(response));
            return;
        }

        var actual = response[2];
        if (actual == brightness)
            _logger.LogInformation("Dell backlight confirmed at {Brightness}%.", actual);
        else
            _logger.LogWarning("Requested {Requested}%, controller reports {Actual}%.",
                brightness, actual);
    }

    private static byte[] ReadExact(SerialPort port, int count)
    {
        var buffer = new byte[count];
        for (var i = 0; i < count; i++)
            buffer[i] = (byte)port.ReadByte();
        return buffer;
    }

    public override void Dispose()
    {
        try { _brightnessWatcher?.Stop(); } catch { }
        _brightnessWatcher?.Dispose();
        base.Dispose();
    }
}
