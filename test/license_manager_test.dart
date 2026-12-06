// license_manager_test.dart — License Manager Tests
// Virtual Design Silk Screen Studio

import 'package:flutter_test/flutter_test.dart';
import 'package:virtual_design/core/licensing/license_model.dart';

void main() {
  group('LicenseManager', () {
    setUp(() {
      // Setup for tests
    });

    test('License model can be created', () {
      final license = License(
        key: 'TEST-KEY-1234-5678',
        status: LicenseStatus.active,
        licenseHash: 'hash123',
        deviceId: 'device-001',
        activated: DateTime.now(),
        expiryDate: DateTime.now().add(const Duration(days: 365)),
      );

      expect(license.activationKey, 'TEST-KEY-1234-5678');
      expect(license.isExpired, false);
      expect(license.daysRemaining, greaterThan(360));
    });

    test('License expiration check works', () {
      final expiredLicense = License(
        key: 'TEST-KEY',
        status: LicenseStatus.expired,
        licenseHash: 'hash',
        deviceId: 'device-001',
        activated: DateTime.now().subtract(const Duration(days: 400)),
        expiryDate: DateTime.now().subtract(const Duration(days: 1)),
      );

      expect(expiredLicense.isExpired, true);
      expect(expiredLicense.daysRemaining, 0);
    });

    test('License JSON serialization works', () {
      final license = License(
        key: 'TEST-KEY-1234-5678',
        status: LicenseStatus.active,
        licenseHash: 'hash123',
        deviceId: 'device-001',
        activated: DateTime.now(),
        expiryDate: DateTime.now().add(const Duration(days: 365)),
      );

      final json = license.toJson();
      expect(json['activationKey'], 'TEST-KEY-1234-5678');
      expect(json['deviceId'], 'device-001');

      final restored = License.fromJson(json);
      expect(restored.activationKey, license.activationKey);
      expect(restored.deviceId, license.deviceId);
    });

    test('License copyWith creates modified copy', () {
      final license = License(
        key: 'TEST-KEY',
        status: LicenseStatus.active,
        licenseHash: 'hash',
        deviceId: 'device-001',
        activated: DateTime.now(),
        expiryDate: DateTime.now().add(const Duration(days: 365)),
      );

      final modified = license.copyWith(
        key: 'NEW-TEST-KEY',
      );

      expect(modified.activationKey, 'NEW-TEST-KEY');
      expect(modified.deviceId, 'device-001'); // Unchanged
    });

    test('LicenseStatus enum has descriptions', () {
      expect(LicenseStatus.active.description.toLowerCase(), contains('active'));
      expect(LicenseStatus.notActivated.description.toLowerCase(),
          contains('activate'));
      expect(LicenseStatus.expired.description.toLowerCase(),
          contains('expired'));
    });

    test('LicenseStatus.requiresActivation check', () {
      expect(LicenseStatus.valid.requiresActivation, false);
      expect(LicenseStatus.notActivated.requiresActivation, true);
      // An expired license needs renewal, not first-time activation.
      expect(LicenseStatus.expired.requiresActivation, false);
    });
  });
}
