import 'package:flutter/material.dart';
import 'dart:async';
import 'dart:convert';
import 'package:http/http.dart' as http;

void main() {
  runApp(const IncubatorMonitorApp());
}

class IncubatorMonitorApp extends StatelessWidget {
  const IncubatorMonitorApp({Key? key}) : super(key: key);

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'Incubator Monitor',
      debugShowCheckedModeBanner: false,
      theme: ThemeData(
        brightness: Brightness.dark,
        primarySwatch: Colors.blue,
        scaffoldBackgroundColor: const Color(0xFF0A0E21),
        fontFamily: 'SF Pro',
      ),
      home: const MonitorScreen(),
    );
  }
}

class MonitorScreen extends StatefulWidget {
  const MonitorScreen({Key? key}) : super(key: key);

  @override
  State<MonitorScreen> createState() => _MonitorScreenState();
}

class _MonitorScreenState extends State<MonitorScreen> {
  // Server URL - Replace with your local server URL
  String serverUrl = 'https://zee1604-monitorly.hf.space/api/data';

  Timer? _timer;
  bool isConnected = false;

  // Sensor data
  double temperature = 0.0;
  double humidity = 0.0;
  int heartRate = 0;
  String skinColor = '#FFFFFF';

  // Normal ranges
  final double tempMin = 35;
  final double tempMax = 37.5;
  final double humidityMin = 40.0;
  final double humidityMax = 60.0;
  final int heartRateMin = 100;
  final int heartRateMax = 160;

  // Warning management
  Set<String> _acknowledgedWarnings = {};
  DateTime? _lastWarningTime;
  final int _warningCooldownSeconds = 30; // Show warnings max every 30 seconds
  String? _currentWarning; // Track the most critical warning

  @override
  void initState() {
    super.initState();
    _startDataFetching();
  }

  @override
  void dispose() {
    _timer?.cancel();
    super.dispose();
  }

  void _startDataFetching() {
    _timer = Timer.periodic(const Duration(seconds: 2), (timer) {
      _fetchData();
    });
  }

  Future<void> _fetchData() async {
    try {
      final response = await http.get(Uri.parse(serverUrl)).timeout(
        const Duration(seconds: 5),
      );

      if (response.statusCode == 200) {
        final data = json.decode(response.body);
        setState(() {
          temperature = (data['temperature'] ?? 0.0).toDouble();
          humidity = (data['humidity'] ?? 0.0).toDouble();
          heartRate = (data['heartRate'] ?? 0).toInt();
          skinColor = data['skinColor'] ?? '#FFFFFF';
          isConnected = true;
        });
        _checkAbnormalities();
      }
    } catch (e) {
      setState(() {
        isConnected = false;
      });
    }
  }

  void _checkAbnormalities() {
    // Priority order: 1=Critical, 2=Warning, 3=Info
    Map<String, Map<String, dynamic>> warnings = {};

    // Critical: Temperature
    if (temperature < tempMin || temperature > tempMax) {
      warnings['temp'] = {
        'message': 'Temperature abnormal: ${temperature.toStringAsFixed(1)}°C',
        'priority': 1,
        'icon': Icons.thermostat,
        'color': Colors.red,
      };
    }

    // Critical: Heart Rate
    if (heartRate < heartRateMin || heartRate > heartRateMax) {
      warnings['heart'] = {
        'message': 'Heart rate abnormal: $heartRate BPM',
        'priority': 1,
        'icon': Icons.favorite,
        'color': Colors.red,
      };
    }

    // Critical: Jaundice
    if (_isJaundiceDetected()) {
      warnings['jaundice'] = {
        'message': 'Possible jaundice detected - skin color abnormal',
        'priority': 1,
        'icon': Icons.face,
        'color': Colors.amber,
      };
    }

    // Warning: Humidity
    if (humidity < humidityMin || humidity > humidityMax) {
      warnings['humidity'] = {
        'message': 'Humidity abnormal: ${humidity.toStringAsFixed(1)}%',
        'priority': 2,
        'icon': Icons.water_drop,
        'color': Colors.orange,
      };
    }

    // Show only the highest priority warning that hasn't been acknowledged
    _showMostCriticalWarning(warnings);
  }

  void _showMostCriticalWarning(Map<String, Map<String, dynamic>> warnings) {
    if (warnings.isEmpty) {
      setState(() {
        _currentWarning = null;
      });
      return;
    }

    // Check cooldown period
    if (_lastWarningTime != null) {
      final timeSinceLastWarning = DateTime.now().difference(_lastWarningTime!).inSeconds;
      if (timeSinceLastWarning < _warningCooldownSeconds) {
        return; // Don't show new warnings during cooldown
      }
    }

    // Sort warnings by priority (lower number = higher priority)
    var sortedWarnings = warnings.entries.toList()
      ..sort((a, b) => a.value['priority'].compareTo(b.value['priority']));

    // Find the first warning that hasn't been acknowledged
    for (var entry in sortedWarnings) {
      if (!_acknowledgedWarnings.contains(entry.key)) {
        _showSingleWarningDialog(
          entry.key,
          entry.value['message'],
          entry.value['icon'],
          entry.value['color'],
        );
        setState(() {
          _currentWarning = entry.key;
        });
        break;
      }
    }

    // If all warnings have been acknowledged, clear the acknowledgment list
    // and show the most critical one again
    if (_currentWarning == null && sortedWarnings.isNotEmpty) {
      _acknowledgedWarnings.clear();
      var firstWarning = sortedWarnings.first;
      _showSingleWarningDialog(
        firstWarning.key,
        firstWarning.value['message'],
        firstWarning.value['icon'],
        firstWarning.value['color'],
      );
      setState(() {
        _currentWarning = firstWarning.key;
      });
    }
  }

  void _showSingleWarningDialog(String warningKey, String message, IconData icon, Color color) {
    _lastWarningTime = DateTime.now();

    showDialog(
      context: context,
      barrierDismissible: false, // User must acknowledge
      builder: (context) => AlertDialog(
        backgroundColor: const Color(0xFF1D1E33),
        title: Row(
          children: [
            Icon(icon, color: color, size: 32),
            const SizedBox(width: 12),
            const Expanded(
              child: Text(
                'Alert',
                style: TextStyle(color: Colors.white, fontSize: 20),
              ),
            ),
          ],
        ),
        content: Column(
          mainAxisSize: MainAxisSize.min,
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Text(
              message,
              style: const TextStyle(
                color: Colors.white,
                fontSize: 16,
                height: 1.5,
              ),
            ),
            const SizedBox(height: 16),
            Text(
              'This alert will not appear again for ${_warningCooldownSeconds} seconds.',
              style: const TextStyle(
                color: Colors.white54,
                fontSize: 12,
                fontStyle: FontStyle.italic,
              ),
            ),
          ],
        ),
        actions: [
          TextButton(
            onPressed: () {
              setState(() {
                _acknowledgedWarnings.add(warningKey);
              });
              Navigator.pop(context);
            },
            child: const Text(
              'Acknowledge',
              style: TextStyle(color: Colors.blue, fontSize: 16),
            ),
          ),
        ],
      ),
    );
  }

  bool _isJaundiceDetected() {
    try {
      final colorHex = skinColor.replaceAll('#', '');
      final r = int.parse(colorHex.substring(0, 2), radix: 16);
      final g = int.parse(colorHex.substring(2, 4), radix: 16);
      final b = int.parse(colorHex.substring(4, 6), radix: 16);

      // Yellow has high R and G, low B
      return (r > 200 && g > 180 && b < 150);
    } catch (e) {
      return false;
    }
  }

  bool _isAbnormal(String type) {
    switch (type) {
      case 'temp':
        return temperature < tempMin || temperature > tempMax;
      case 'humidity':
        return humidity < humidityMin || humidity > humidityMax;
      case 'heart':
        return heartRate < heartRateMin || heartRate > heartRateMax;
      case 'skin':
        return _isJaundiceDetected();
      default:
        return false;
    }
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      body: SafeArea(
        child: Column(
          children: [
            // Header
            Padding(
              padding: const EdgeInsets.all(24.0),
              child: Row(
                mainAxisAlignment: MainAxisAlignment.spaceBetween,
                children: [
                  const Text(
                    'Incubator Monitor',
                    style: TextStyle(
                      fontSize: 28,
                      fontWeight: FontWeight.bold,
                      color: Colors.white,
                    ),
                  ),
                  Container(
                    padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 6),
                    decoration: BoxDecoration(
                      color: isConnected ? Colors.green.withOpacity(0.2) : Colors.red.withOpacity(0.2),
                      borderRadius: BorderRadius.circular(20),
                    ),
                    child: Row(
                      children: [
                        Container(
                          width: 8,
                          height: 8,
                          decoration: BoxDecoration(
                            color: isConnected ? Colors.green : Colors.red,
                            shape: BoxShape.circle,
                          ),
                        ),
                        const SizedBox(width: 6),
                        Text(
                          isConnected ? 'Live' : 'Offline',
                          style: TextStyle(
                            color: isConnected ? Colors.green : Colors.red,
                            fontSize: 12,
                            fontWeight: FontWeight.w600,
                          ),
                        ),
                      ],
                    ),
                  ),
                ],
              ),
            ),

            // Warning Summary Banner (if any active warnings)
            if (_hasActiveWarnings())
              Container(
                margin: const EdgeInsets.symmetric(horizontal: 16, vertical: 8),
                padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 12),
                decoration: BoxDecoration(
                  color: Colors.amber.withOpacity(0.2),
                  borderRadius: BorderRadius.circular(12),
                  border: Border.all(color: Colors.amber, width: 1),
                ),
                child: Row(
                  children: [
                    const Icon(Icons.info_outline, color: Colors.amber, size: 20),
                    const SizedBox(width: 12),
                    Expanded(
                      child: Text(
                        '${_countActiveWarnings()} active alert(s) - Check cards below',
                        style: const TextStyle(
                          color: Colors.white,
                          fontSize: 13,
                          fontWeight: FontWeight.w500,
                        ),
                      ),
                    ),
                  ],
                ),
              ),

            // Data Cards
            Expanded(
              child: Padding(
                padding: const EdgeInsets.symmetric(horizontal: 16.0),
                child: GridView.count(
                  crossAxisCount: 2,
                  childAspectRatio: 1.1,
                  crossAxisSpacing: 16,
                  mainAxisSpacing: 16,
                  children: [
                    _buildDataCard(
                      'Temperature',
                      '${temperature.toStringAsFixed(1)}°C',
                      Icons.thermostat,
                      Colors.orange,
                      _isAbnormal('temp'),
                    ),
                    _buildDataCard(
                      'Humidity',
                      '${humidity.toStringAsFixed(1)}%',
                      Icons.water_drop,
                      Colors.blue,
                      _isAbnormal('humidity'),
                    ),
                    _buildDataCard(
                      'Heart Rate',
                      '$heartRate BPM',
                      Icons.favorite,
                      Colors.red,
                      _isAbnormal('heart'),
                    ),
                  ],
                ),
              ),
            ),

            // Skin Color Card
            Padding(
              padding: const EdgeInsets.all(16.0),
              child: Container(
                padding: const EdgeInsets.all(20),
                decoration: BoxDecoration(
                  color: const Color(0xFF1D1E33),
                  borderRadius: BorderRadius.circular(20),
                  border: _isAbnormal('skin')
                      ? Border.all(color: Colors.amber, width: 2)
                      : null,
                ),
                child: Row(
                  children: [
                    Icon(
                      Icons.face,
                      color: Colors.pink.shade300,
                      size: 32,
                    ),
                    const SizedBox(width: 16),
                    Expanded(
                      child: Column(
                        crossAxisAlignment: CrossAxisAlignment.start,
                        children: [
                          const Text(
                            'Skin Color',
                            style: TextStyle(
                              color: Colors.white60,
                              fontSize: 14,
                            ),
                          ),
                          const SizedBox(height: 4),
                          Text(
                            _isJaundiceDetected() ? 'Abnormal (Check for jaundice)' : 'Normal',
                            style: TextStyle(
                              color: _isAbnormal('skin') ? Colors.amber : Colors.white,
                              fontSize: 16,
                              fontWeight: FontWeight.bold,
                            ),
                          ),
                        ],
                      ),
                    ),
                    Container(
                      width: 50,
                      height: 50,
                      decoration: BoxDecoration(
                        color: Color(int.parse(skinColor.replaceAll('#', '0xFF'))),
                        borderRadius: BorderRadius.circular(12),
                        border: Border.all(color: Colors.white24, width: 2),
                      ),
                    ),
                  ],
                ),
              ),
            ),
          ],
        ),
      ),
    );
  }

  bool _hasActiveWarnings() {
    return _isAbnormal('temp') ||
        _isAbnormal('humidity') ||
        _isAbnormal('heart') ||
        _isAbnormal('skin');
  }

  int _countActiveWarnings() {
    int count = 0;
    if (_isAbnormal('temp')) count++;
    if (_isAbnormal('humidity')) count++;
    if (_isAbnormal('heart')) count++;
    if (_isAbnormal('skin')) count++;
    return count;
  }

  Widget _buildDataCard(String title, String value, IconData icon, Color color, bool isAbnormal) {
    return Container(
      padding: const EdgeInsets.all(20),
      decoration: BoxDecoration(
        color: const Color(0xFF1D1E33),
        borderRadius: BorderRadius.circular(20),
        border: isAbnormal ? Border.all(color: Colors.amber, width: 2) : null,
      ),
      child: Column(
        mainAxisAlignment: MainAxisAlignment.spaceBetween,
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            mainAxisAlignment: MainAxisAlignment.spaceBetween,
            children: [
              Icon(icon, color: color, size: 28),
              if (isAbnormal)
                const Icon(Icons.warning_amber_rounded, color: Colors.amber, size: 20),
            ],
          ),
          Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Text(
                title,
                style: const TextStyle(
                  color: Colors.white60,
                  fontSize: 12,
                ),
              ),
              const SizedBox(height: 4),
              Text(
                value,
                style: TextStyle(
                  color: isAbnormal ? Colors.amber : Colors.white,
                  fontSize: 20,
                  fontWeight: FontWeight.bold,
                ),
              ),
            ],
          ),
        ],
      ),
    );
  }
}