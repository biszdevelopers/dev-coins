---
title: Evidence
description: Upload proof for submissions, claims, complaints, and valuations in chunks, track its review status, and (for reviewers) record evidence decisions.
section: Contribute
order: 120
---

# Evidence

Evidence holds files that prove work, claims, complaints, or valuations. New files stay **Quarantined** until an administrator or auditor reviews them. Uploads are sent in chunks of 512 KB, with a 20 MB limit per file.

**Who this is for:** every signed-in member can upload and see records they are allowed to see. Administrators and auditors also see **Evidence review**. **Before you start:** sign in. If the file belongs to a specific record, have that record's id ready (for example a submission id, claim id, or complaint reference).

[[shot:evidence-overview|Evidence page with Upload evidence form, Evidence records table, and Evidence review panel|Upload evidence with an association, category, and visibility; new files stay quarantined until review.]]

## Upload evidence

1. Open **Evidence** from **Contribute**.
2. In **Upload evidence**, press **File** and choose a file up to 20 MB. Empty files are rejected.
3. Choose **Association**: **General**, **Bounty submission**, **AI subsidy claim**, **Complaint**, **Asset valuation**, or **Atlas challenge submission**.
4. Unless the association is **General**, enter the **Associated record id** (the field is disabled for General).
5. Choose **Category**: Document, Source code, Repository evidence, Executable or build, Image, Video, Audio, Structured data, Test report or benchmark, AI usage evidence, Creative work, External work, or Other.
6. Choose **Visibility**: **Private**, **Reviewers**, or **Organization**. Organization visibility is required for an image to be usable as a profile picture.
7. Press **Upload file** and keep the page open until **Upload progress** reaches 100%.

**What happens next:** the notice says "Upload complete. The evidence is quarantined until reviewed." The file appears in **Evidence records** with status **Quarantined** and scan status such as **Clean** or **Pending**. After review its status becomes **Verified**, **Insufficient**, **Irrelevant**, **Disputed**, **Rejected**, or **Clarification required**.

[[shot:evidence-upload-form|Upload evidence form with File, Association, Associated record id, Category, Visibility, Upload progress, and Upload file|Choose the association and visibility before uploading; keep the page open until the progress bar completes.]]

[[shot:evidence-upload-result|Evidence records table after upload showing the file with Quarantined status and Clean scan|New uploads appear as Quarantined until a reviewer records a decision.]]

[[video:evidence-upload|Upload evidence and check its status]]

**Common errors:**

- "Choose a file." — no file selected.
- "The file is empty." — choose a non-empty file.
- "The file exceeds the 20 MB limit." — compress or split the file.
- "Enter the associated record id." — non-General associations need the record id.
- A chunk error mid-upload leaves the record incomplete; upload again.

## Find and download evidence

1. In **Evidence records**, read **File**, **Category**, **Size**, **Status**, **Scan**, **Uploader**, and **Uploaded**.
2. Press **Download** in the last column to save the file you are allowed to access.
3. Use the status and scan columns to see whether the file is still **Quarantined**, **Verified**, or another decision. If no evidence exists the panel says "No evidence has been uploaded yet."

**Common errors:** "Could not load evidence." — reload, or sign in again if the session expired. You can only download records your visibility permits.

## Review evidence (administrators and auditors)

1. Scroll to **Evidence review**. The **Evidence** selector lists files with status **Quarantined**; if none are waiting it says "No evidence is waiting for review."
2. Choose the **Evidence** record.
3. Choose **Decision**: **Verified**, **Insufficient**, **Irrelevant**, **Disputed**, **Rejected**, or **Clarification required**.
4. Enter a **Reason**. It is required for every decision except **Verified** (at least 3 characters).
5. Press **Record review**.

**What happens next:** "Evidence review recorded." The file status updates and the uploader sees the decision. **Common errors:** "Select an evidence record."; "Enter a reason for this decision."

[[shot:evidence-review-form|Evidence review panel with Evidence selector, Decision selector, Reason text area, and Record review button|Reviewers record a decision and reason; the reason is required unless the evidence is Verified.]]

## Related tasks

- [Bounties](bounties.html) for attaching evidence to a submission.
- [AI subsidy](ai-subsidy.html) for claim evidence references.
- [Profile](profile.html) to use a verified image as your profile picture.
- [Assets](assets.html) for valuation evidence.
- [Glossary](glossary.html) for **Evidence**, **Quarantined**, and **Content hash**.
