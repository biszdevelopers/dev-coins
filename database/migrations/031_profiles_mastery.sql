-- Consent-controlled member profiles and evidence-backed mastery stages.

ALTER TABLE members
    ADD COLUMN IF NOT EXISTS biography text NOT NULL DEFAULT '';
ALTER TABLE members
    ADD COLUMN IF NOT EXISTS avatar_evidence_id uuid REFERENCES evidence_items(id);
ALTER TABLE members
    ADD COLUMN IF NOT EXISTS favorite_card_code text REFERENCES card_definitions(code);
ALTER TABLE members
    ADD COLUMN IF NOT EXISTS profile_visibility text NOT NULL DEFAULT 'PRIVATE'
    CHECK (profile_visibility IN ('PRIVATE', 'MEMBERS'));
ALTER TABLE members
    ADD COLUMN IF NOT EXISTS show_contributions boolean NOT NULL DEFAULT false;
ALTER TABLE members
    ADD COLUMN IF NOT EXISTS show_collection boolean NOT NULL DEFAULT false;
ALTER TABLE members
    ADD COLUMN IF NOT EXISTS show_achievements boolean NOT NULL DEFAULT false;
ALTER TABLE members
    ADD COLUMN IF NOT EXISTS selected_mastery_tracks text[] NOT NULL DEFAULT '{}';

CREATE TABLE mastery_tracks (
    code        text PRIMARY KEY,
    name        text NOT NULL,
    description text NOT NULL DEFAULT '',
    sort_order  integer NOT NULL DEFAULT 0
);

INSERT INTO mastery_tracks (code, name, description, sort_order) VALUES
    ('programming', 'Programming', 'Implementation, correctness, and maintainable code.', 1),
    ('algorithms', 'Algorithms', 'Problem modelling, complexity, and algorithmic reasoning.', 2),
    ('systems', 'Systems', 'Operating systems, networking, storage, and hardware.', 3),
    ('web-development', 'Web development', 'Accessible interfaces, browsers, and web services.', 4),
    ('mathematics', 'Mathematics', 'Proof, analysis, statistics, and numerical reasoning.', 5),
    ('research', 'Research', 'Investigation, sources, experiments, and written findings.', 6),
    ('art', 'Art', 'Original visual work, illustration, and visual storytelling.', 7),
    ('design', 'Design', 'Interaction, information design, and visual systems.', 8),
    ('security', 'Security', 'Threat modelling, defensive engineering, and review.', 9),
    ('education', 'Education', 'Teaching, explanation, assessment, and learning design.', 10),
    ('open-source', 'Open source', 'Licensing, community work, maintenance, and release.', 11);

CREATE TABLE mastery_stages (
    track_code text NOT NULL REFERENCES mastery_tracks(code),
    stage      integer NOT NULL CHECK (stage BETWEEN 1 AND 5),
    name       text NOT NULL,
    criteria   text NOT NULL,
    PRIMARY KEY (track_code, stage)
);

INSERT INTO mastery_stages (track_code, stage, name, criteria)
SELECT t.code, s.stage, s.name, replace(s.criteria, '{track}', t.name)
FROM mastery_tracks t
CROSS JOIN (VALUES
    (1, 'Explorer',
     'Publish at least one reviewed contribution in {track}.'),
    (2, 'Practitioner',
     'Publish three reviewed contributions in {track} with evidence of sound practice.'),
    (3, 'Specialist',
     'Publish a substantial body of reviewed {track} work or one advanced result.'),
    (4, 'Expert',
     'Lead substantial {track} work that is accepted or reviewed as a reference.'),
    (5, 'Fellow',
     'Sustain leadership in {track}, mentor others, and publish durable reference work.')
) AS s(stage, name, criteria);

CREATE TABLE member_mastery (
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL,
    track_code      text NOT NULL REFERENCES mastery_tracks(code),
    stage           integer NOT NULL CHECK (stage BETWEEN 1 AND 5),
    evidence        text NOT NULL,
    awarded_by      uuid NOT NULL REFERENCES members(id),
    awarded_at      timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (organization_id, member_id, track_code),
    FOREIGN KEY (member_id, organization_id) REFERENCES members (id, organization_id)
);
CREATE INDEX member_mastery_track_idx
    ON member_mastery (organization_id, track_code, stage);
