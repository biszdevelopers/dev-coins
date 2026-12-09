-- Atlas campaign definitions, chapter progress, and educational challenges.

CREATE TABLE atlas_regions (
    code        text PRIMARY KEY,
    name        text NOT NULL,
    description text NOT NULL DEFAULT '',
    sort_order  integer NOT NULL DEFAULT 0,
    published   boolean NOT NULL DEFAULT true
);

CREATE TABLE atlas_challenges (
    code              text PRIMARY KEY,
    title             text NOT NULL,
    prompt            text NOT NULL,
    kind              text NOT NULL CHECK (kind IN (
                          'CODING','WRITING','RESEARCH','DESIGN','OTHER')),
    difficulty        text NOT NULL CHECK (difficulty IN (
                          'INTRO','STANDARD','ADVANCED','EXPERT')),
    xp_reward         integer NOT NULL DEFAULT 0 CHECK (xp_reward >= 0),
    evidence_required text NOT NULL DEFAULT '',
    rubric            jsonb NOT NULL DEFAULT '{}'::jsonb,
    published         boolean NOT NULL DEFAULT true
);

CREATE TABLE atlas_chapters (
    code              text PRIMARY KEY,
    region_code       text NOT NULL REFERENCES atlas_regions(code),
    title             text NOT NULL,
    description       text NOT NULL DEFAULT '',
    knowledge_entry   text NOT NULL DEFAULT '',
    sort_order        integer NOT NULL DEFAULT 0,
    prerequisite_code text REFERENCES atlas_chapters(code),
    scenario_code     text,
    challenge_code    text REFERENCES atlas_challenges(code),
    xp_reward         integer NOT NULL DEFAULT 0 CHECK (xp_reward >= 0),
    published         boolean NOT NULL DEFAULT true,
    CHECK (prerequisite_code IS NULL OR prerequisite_code <> code)
);
CREATE INDEX atlas_chapters_region_idx
    ON atlas_chapters (region_code, sort_order);

CREATE TABLE atlas_progress (
    organization_id  uuid NOT NULL REFERENCES organizations(id),
    member_id        uuid NOT NULL,
    chapter_code     text NOT NULL REFERENCES atlas_chapters(code),
    completed_at     timestamptz NOT NULL DEFAULT now(),
    reward_claimed_at timestamptz,
    xp_awarded       integer NOT NULL DEFAULT 0 CHECK (xp_awarded >= 0),
    PRIMARY KEY (organization_id, member_id, chapter_code),
    FOREIGN KEY (member_id, organization_id) REFERENCES members (id, organization_id)
);
CREATE INDEX atlas_progress_member_idx
    ON atlas_progress (organization_id, member_id, completed_at DESC);

CREATE TABLE atlas_challenge_submissions (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL,
    challenge_code  text NOT NULL REFERENCES atlas_challenges(code),
    content         text NOT NULL,
    status          text NOT NULL DEFAULT 'SUBMITTED' CHECK (status IN (
                        'SUBMITTED','ACCEPTED','REVISION_REQUESTED','REJECTED')),
    score           integer CHECK (score BETWEEN 0 AND 100),
    feedback        text NOT NULL DEFAULT '',
    reviewer_id     uuid REFERENCES members(id),
    decided_at      timestamptz,
    created_at      timestamptz NOT NULL DEFAULT now(),
    FOREIGN KEY (member_id, organization_id) REFERENCES members (id, organization_id)
);
CREATE INDEX atlas_submissions_member_idx
    ON atlas_challenge_submissions (organization_id, member_id, created_at DESC);
CREATE INDEX atlas_submissions_status_idx
    ON atlas_challenge_submissions (organization_id, status, created_at);
CREATE UNIQUE INDEX atlas_submissions_accepted_once_idx
    ON atlas_challenge_submissions (organization_id, member_id, challenge_code)
    WHERE status = 'ACCEPTED';

CREATE TRIGGER atlas_submissions_immutable
    BEFORE DELETE ON atlas_challenge_submissions
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();

INSERT INTO atlas_regions (code, name, description, sort_order) VALUES
    ('foundations', 'Foundations',
     'Start with the habits that keep a small club shipping: read the system, reproduce the failure, and leave a record.', 1),
    ('practice', 'Practice',
     'Turn an incident into reusable knowledge and prove the fix with a test someone else can run.', 2),
    ('systems', 'Systems',
     'Work across components and releases. The goal is a stable service, not a lucky repair.', 3);

INSERT INTO atlas_challenges (code, title, prompt, kind, difficulty, xp_reward, evidence_required, rubric) VALUES
    ('explain-root-cause', 'Explain a root cause',
     'Write a short incident note that separates the trigger from the underlying cause. Include the evidence you used, the fix you chose, and one check that would catch a repeat.',
     'WRITING', 'INTRO', 80,
     'A plain-text incident note of at least 200 characters is required.',
     '{"criteria":[{"name":"Evidence","weight":40,"description":"Names the symptom, the evidence, and the failing mechanism."},{"name":"Fix","weight":30,"description":"Explains why the chosen fix addresses the cause."},{"name":"Prevention","weight":30,"description":"Names a realistic check that would catch a repeat."}]}'::jsonb),
    ('write-regression-test', 'Write a regression test',
     'Describe a regression test for a bug you have seen or fixed. State the setup, the action, the expected result, and why the test would have failed before the fix.',
     'CODING', 'STANDARD', 120,
     'The test plan must include setup, action, expected result, and a failure explanation.',
     '{"criteria":[{"name":"Reproduction","weight":40,"description":"The setup and action reproduce the original failure."},{"name":"Assertion","weight":30,"description":"The expected result is specific and observable."},{"name":"Value","weight":30,"description":"The test protects a real behavior and would have failed before the fix."}]}'::jsonb),
    ('design-review', 'Review a design under load',
     'Pick a service you know. Describe one realistic load pattern, the component that fails first, and the cheapest change that buys time before a larger redesign.',
     'RESEARCH', 'ADVANCED', 150,
     'Name the service, the load pattern, the first failing component, and the trade-off of the proposed change.',
     '{"criteria":[{"name":"Load model","weight":30,"description":"The load pattern is concrete and plausible."},{"name":"Failure point","weight":35,"description":"Identifies the first component to fail and why."},{"name":"Trade-off","weight":35,"description":"The proposed change has a stated cost and limit."}]}'::jsonb);

INSERT INTO atlas_chapters
    (code, region_code, title, description, knowledge_entry, sort_order,
     prerequisite_code, scenario_code, challenge_code, xp_reward) VALUES
    ('atlas-welcome', 'foundations', 'Read the map',
     'Learn how the Atlas connects scenarios, challenges, and knowledge entries.',
     'The Atlas is a record of work you can explain. Each chapter asks for a scenario result, a reviewed challenge, or a short reading. Completing a chapter pays its XP once. Replaying a scenario is still useful; it does not pay the first-completion reward again.',
     1, NULL, NULL, NULL, 50),
    ('first-deployment', 'foundations', 'Run the first incident',
     'Open the Build Lab and complete the first incident scenario. The Atlas records the verified result, not a claim.',
     'A deployment has a trigger and a cause. Rollback can restore service while the cause remains. Patch only after you can name the failing mechanism and test the correction.',
     2, 'atlas-welcome', 'first-incident', NULL, 100),
    ('root-cause-report', 'practice', 'Write the incident note',
     'Submit the root-cause challenge for review, then return to complete the chapter.',
     'A useful incident note is short enough to read during a review and specific enough to check. Separate what happened from why it happened.',
     1, 'first-deployment', NULL, 'explain-root-cause', 100),
    ('regression-proof', 'practice', 'Prove the fix',
     'Submit the regression-test challenge. The chapter completes when an evaluator accepts the plan.',
     'A regression test fails for the old behavior and passes for the new one. If you cannot state the setup and the expected result, the test is not ready.',
     2, 'root-cause-report', NULL, 'write-regression-test', 150),
    ('incident-response', 'systems', 'Handle a second incident',
     'Complete the first incident scenario with the habits you have built.',
     'Incident response is coordination under uncertainty: protect the service, keep a timeline, and leave the cause visible to the next person.',
     1, 'regression-proof', 'first-incident', NULL, 120),
    ('release-readiness', 'systems', 'Ship a difficult release',
     'Complete the Friday deploy scenario and show that verification comes before confidence.',
     'A release is ready when the rollback path, the verification step, and the owner are all clear. A green build is evidence, not a guarantee.',
     2, 'incident-response', 'friday-deploy', NULL, 120);
