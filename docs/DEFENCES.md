# Demonstrations and defences

A defence is the reviewer's check that the participant can explain the submitted
work. It is recorded in DCMS even when the demonstration happens in person.

## Schedule

The assigned bounty reviewer or an administrator schedules a defence with:

- the submission,
- a time ordinarily within five days,
- `IN_PERSON`, `REMOTE`, or `ASYNCHRONOUS` mode,
- optional notes.

The participant is notified. A defence is unique per submission.

## Questions and responses

The reviewer adds questions. The participant answers each question once; an
answer can be corrected before the defence is completed. A different member
cannot answer. Participants can decline a required defence; this records a zero
understanding score and notifies the reviewer.

## Outcome

The reviewer records an understanding score from 0 to 100 and an outcome note.
The score is a verified record, not an automatic pass or reward. A completed
defence cannot be completed again. The bounty review can then use the score and
the written evidence.

## API

| Method | Path | Purpose |
|---|---|---|
| GET | `/defences` | Own defences, or the reviewer queue |
| POST | `/bounties/submissions/{id}/defence` | Schedule a defence |
| POST | `/defences/{id}/questions` | Add a reviewer question |
| POST | `/defences/{id}/responses` | Participant answers a question |
| POST | `/defences/{id}/complete` | Record the understanding score |
| POST | `/defences/{id}/decline` | Participant declines the defence |

## Limits

The defence record does not automatically block bounty settlement; reviewers
must consider it. Remote demonstrations use the same record and do not add a
video service. Scheduling is manual, not calendar-integrated.
