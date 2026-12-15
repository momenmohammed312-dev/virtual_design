import 'dart:typed_data';

import 'plate.dart';

/// Composites enabled plate proxies (dark-to-light order) over white.
///
/// Plate proxies are already ink-blended over white by the core, so any
/// non-white pixel wins; later plates overwrite earlier ones where marks
/// overlap. Proxies with mismatching dimensions are skipped (the core
/// produces uniform dimensions for one project). An empty list yields a
/// 1x1 white proxy.
PlateProxy compositePlateProxies(List<PlateProxy> proxies) {
  if (proxies.isEmpty) {
    return PlateProxy(
      width: 1,
      height: 1,
      rgbaBytes: Uint8List.fromList(<int>[255, 255, 255, 255]),
    );
  }
  final first = proxies.first;
  final out = Uint8List(first.width * first.height * 4);
  for (var i = 0; i < out.length; i++) {
    out[i] = 255;
  }
  for (final proxy in proxies) {
    if (proxy.width != first.width || proxy.height != first.height) {
      continue;
    }
    final bytes = proxy.rgbaBytes;
    for (var i = 0; i < out.length; i += 4) {
      if (bytes[i] != 255 || bytes[i + 1] != 255 || bytes[i + 2] != 255) {
        out[i] = bytes[i];
        out[i + 1] = bytes[i + 1];
        out[i + 2] = bytes[i + 2];
        out[i + 3] = bytes[i + 3];
      }
    }
  }
  return PlateProxy(
    width: first.width,
    height: first.height,
    rgbaBytes: out,
  );
}
