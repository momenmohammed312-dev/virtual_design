import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';
import 'package:virtual_design/v2/features/plates/domain/plate.dart';
import 'package:virtual_design/v2/features/plates/domain/plate_composite.dart';

/// Pure compositing behind the export preview (enabled plates over white).
void main() {
  PlateProxy proxy(List<int> rgba) => PlateProxy(
        width: 2,
        height: 1,
        rgbaBytes: Uint8List.fromList(rgba),
      );

  test('empty input yields a 1x1 white proxy', () {
    final result = compositePlateProxies(<PlateProxy>[]);

    expect(result.width, 1);
    expect(result.height, 1);
    expect(result.rgbaBytes, <int>[255, 255, 255, 255]);
  });

  test('later non-white pixels win over earlier plates', () {
    final first = proxy(<int>[255, 0, 0, 255, 255, 255, 255, 255]);
    final second = proxy(<int>[255, 255, 255, 255, 0, 0, 255, 255]);

    final result = compositePlateProxies(<PlateProxy>[first, second]);

    expect(result.width, 2);
    expect(result.rgbaBytes, <int>[255, 0, 0, 255, 0, 0, 255, 255]);
  });

  test('mismatched dimensions are skipped', () {
    final first = proxy(<int>[10, 20, 30, 255, 255, 255, 255, 255]);
    final odd = PlateProxy(
      width: 1,
      height: 1,
      rgbaBytes: Uint8List.fromList(<int>[0, 0, 0, 255]),
    );

    final result = compositePlateProxies(<PlateProxy>[first, odd]);

    expect(result.rgbaBytes[0], 10);
    expect(result.rgbaBytes[4], 255);
  });
}
