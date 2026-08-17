# Publishing `rec` on Google Play

Everything the Play Console asks for, with the answers already worked out.
Build steps live in `README.md`; the policy text lives in `PRIVACY.md`.

Two things must be decided by a human before any of this matters:

1. **The package name `com.jk.rec` is permanent.** Play keys the listing on it
   and it can never be changed — a rename means a new listing with zero
   installs. It is set in `AndroidManifest.xml` and `Makefile` (`PKG`).
2. **The upload key must survive.** `make release-key` writes
   `~/.android/rec-upload.jks`. Back it up off the machine, with its password.

## Artwork

`make store` writes all of it to `build/store/`. Every screenshot is the real
`render()` output, so the listing always matches the shipping app.

| File | Size | Where it goes |
| --- | --- | --- |
| `icon-512.png` | 512×512 | App icon |
| `feature.png` | 1024×500 | Feature graphic |
| `01-idle.png` … `04-settings.png` | 1080×1920 | Phone screenshots (min 2, max 8) |
| `05-tablet-idle.png`, `06-tablet-playing.png` | 1920×1200 | 7" and 10" tablet screenshots |

Upload the same two tablet images under both the 7-inch and 10-inch slots.
They are not strictly required, but without tablet screenshots Play limits how
the app is surfaced on large screens — and since Android 16 ignores
`screenOrientation` there, that landscape layout is what tablet users get.

## Store listing

**App name** (30 char limit) — `rec: volatile recorder`

Alternatives, if that reads oddly: `rec — nothing is saved`, or plain `rec`.
Avoid keyword stuffing; Play rejects promotional titles.

**Short description** (80 char limit):

> Record, listen back, try again. Nothing is ever saved.

**Full description** (4000 char limit):

> rec is a two-button audio recorder with one idea behind it: the recording
> is not a file, it is a mirror.
>
> Tap the top half of the screen to record. Tap the bottom half to hear
> yourself back. Tap record again and the last take is replaced. That is the
> whole app.
>
> Nothing is ever saved. Your take lives in memory while the app is open and
> is gone the moment it closes — no files, no recordings list, no export, no
> cloud, nothing to name, nothing to delete later. If you play an instrument,
> practise a language, rehearse a speech, or work on your singing, this is the
> loop you actually want: play a phrase, listen, adjust, go again, without
> accumulating a folder of clips you will never open.
>
> • Two controls. Record on top, play on the bottom.
> • Elapsed time while recording; position and length while playing.
> • Pause, resume and stop during playback.
> • Tap play while recording to stop and hear the take immediately.
> • Optional keep-screen-on and fullscreen switches.
> • Up to ten minutes per take.
>
> Deliberately absent: accounts, ads, analytics, trackers, and network access
> of any kind. The app asks for the microphone permission and nothing else —
> it cannot reach the internet, cannot read your files, and cannot write any.
>
> rec is free software (GPL-3.0-or-later) written in a single C file, with no
> third-party libraries. The source is published, so "nothing is saved and
> nothing is sent" is a claim you can check rather than trust.

**Category:** Music & Audio (Tools is a defensible second choice.)
**Tags:** voice recorder, audio, practice
**Contact email:** required and shown publicly — use an address you are happy
to publish. It must match the one in `PRIVACY.md`.
**Privacy policy URL:** required. Host `PRIVACY.md` somewhere public and
stable — a GitHub repo file, GitHub Pages, or a gist all qualify. Replace the
`REPLACE-WITH-CONTACT-EMAIL` placeholder in it first.

## Content rating (IARC questionnaire)

Category: **Utility, Productivity, Communication or Other** — not a game.

Every content question is **No**:

| Question area | Answer |
| --- | --- |
| Violence, blood, or realistic violence | No |
| Fear, horror, or disturbing content | No |
| Sexual content or nudity | No |
| Crude humour, profanity, or offensive language | No |
| Drugs, alcohol, or tobacco references | No |
| Gambling, simulated gambling, or contests | No |
| Users can interact, communicate, or exchange content | No |
| Shares the user's location with other users | No |
| Shares the user's personal information with third parties | No |
| Allows purchase of digital goods | No |
| Provides unrestricted access to the internet | No |
| Contains user-generated content visible to others | No |

The audio you record is not "user-generated content" in the questionnaire's
sense: it cannot be shared, uploaded, or seen by anyone else — it cannot even
be saved.

Expected outcome: **Everyone / PEGI 3 / USK 0 / ACB G**, no interactive
elements, no ads.

## Target audience and content

- **Target age groups:** select **18 and over** only.
  Selecting any group under 18 pulls the app into the Families policy
  programme, which brings extra listing review, ads and advertising-ID
  restrictions, and a stricter privacy review. There is no upside here: the
  app is a practice tool, not a children's app.
- **Does your store listing appeal to children?** No.
- **Designed for Families programme:** No.
- **Ads:** the app contains no ads.

## Data safety

- **Does your app collect or share any of the required user data types?**
  **No.**

Play defines "collection" as data transmitted off the device. `rec` has no
network code at all, and the microphone samples never leave the process's
memory — they are not written to storage, not sent anywhere, and are discarded
when the app closes. On-device-only, ephemeral processing is explicitly not
collection.

Consequently:

- Data types collected: none. Data types shared: none.
- Advertising ID: not used.
- Encrypted in transit: not applicable (nothing is transmitted).
- Users can request data deletion: not applicable (nothing is retained).
- Independent security review: not claimed.

## The remaining App content sections

| Section | Answer |
| --- | --- |
| App access | All functionality is available without special access — no login, no codes |
| Ads | No ads |
| Government apps | No |
| Financial features | None |
| Health apps | No |
| News app | No |
| COVID-19 contact tracing or status | No |
| Sensitive permission declarations | None needed — `RECORD_AUDIO` is a normal runtime permission, not one of the declaration-gated ones (SMS, call log, all-files access, background location, media access) |

## What only you can do

1. Create the Play Console developer account (one-time US$25) and complete
   identity verification. Expect your developer name and a contact address to
   be publicly displayed on the listing.
2. If this is a **personal** account created after 13 November 2023: run a
   closed test with **at least 12 testers opted in for 14 continuous days**
   before you can apply for production access. Recruit real people; the
   tester-rental services that exist for this are a policy violation.
3. Test on real hardware first — `make install-aab` installs the actual
   bundle. Nothing in the edge-to-edge inset handling has run on a physical
   Android 15 or 16 device yet, and that is the part most likely to need a
   tweak.
4. Create the app in the console, upload `build/rec.aab` from
   `make release VERSION_CODE=n`, and let Play enrol the app in Play App
   Signing (it re-signs with its own key; yours stays the upload key).
5. Fill in the listing, artwork, rating, target audience, and Data safety
   using the answers above, then submit for review.
