# Privacy Policy for `rec`

**App:** rec (`com.jk.rec`)
**Developer:** Jakob Kastelic
**Contact:** REPLACE-WITH-CONTACT-EMAIL
**Last updated:** 17 August 2026

## Summary

`rec` collects nothing, stores nothing, and sends nothing. It has no network
code of any kind. Audio you record exists only in the app's memory while the
app is running, and is gone the moment it stops.

## What the app does with audio

When you tap record, `rec` opens the microphone through the Android audio
system and keeps the incoming samples in a buffer in its own memory (RAM), so
that tapping play can play them back to you.

That buffer is never written to a file, a database, a cache directory, the
media library, external storage, or any other persistent location on the
device. It is never transmitted anywhere. When you record again, the previous
take is overwritten. When Android stops the app, the memory is released and
the recording ceases to exist. There is no way to export, share, or recover a
take, by design.

## Data collected

None.

- No personal or identifying information is requested, collected, or inferred.
- No account, sign-in, or registration exists.
- No analytics, telemetry, crash reporting, advertising, or tracking SDK is
  present. The app contains no third-party libraries at all.
- No device identifiers, location, contacts, photos, files, or usage data are
  read.
- No cookies or similar technologies are used.

## Data shared with third parties

None. Nothing leaves the device, so there is nothing to share, sell, or
disclose. The app makes no network connections and requests no network
permission, which can be verified in its manifest.

## Permissions

`rec` declares exactly one permission:

- **`RECORD_AUDIO` (Microphone)** — required to capture the audio you are
  recording, for the sole purpose of playing it back to you within the same
  session. Android asks for your consent the first time you tap record, and
  you may revoke it at any time in the system settings; the app simply stops
  being able to record.

It declares no other permission — no internet, no storage, no location, no
camera, no contacts, no phone state.

## Data retention and deletion

There is no stored data to retain or delete. Audio is held in volatile memory
only and is discarded when the app's process ends. Uninstalling the app leaves
nothing behind. Because nothing is ever collected or transmitted, there is no
data of yours in the developer's possession and therefore no deletion request
to make; you are welcome to contact the address above with any question.

## Children

The app is not directed at children, contains no ads, no in-app purchases, and
no user-generated content that can be shared or seen by anyone else. It
collects no data from anyone, including children under 13.

## Source code

`rec` is free software under the GPL-3.0-or-later licence. The complete source
is published, so every claim above can be checked rather than taken on trust:
the microphone buffer, the absence of file writes, and the absence of network
code are all visible in a single C source file.

## Changes

If this policy ever changes, the updated version will be published at the same
URL with a new "last updated" date. Material changes will also be noted in the
app's release notes on Google Play.
