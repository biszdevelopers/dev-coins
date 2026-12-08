-- XP provenance, verified progression, the Archive collectible economy,
-- the card market, scratch cards, achievements, and notifications.
--
-- DC remains the only monetary unit and lives in the existing ledger. XP and
-- fragments are independent whole-unit resources with their own append-only
-- event streams and projections.

INSERT INTO roles (code, description) VALUES
    ('ARCHIVE_ADMIN', 'Archive catalog, content and collectible administration'),
    ('TREASURY_ADMIN', 'Procurement, inventory, custody and fulfillment'),
    ('APPEAL_REVIEWER', 'Independent appeal and dispute review'),
    ('MODERATOR', 'Community and market integrity administration')
ON CONFLICT (code) DO UPDATE SET description = EXCLUDED.description;

CREATE UNIQUE INDEX IF NOT EXISTS members_id_org_idx
    ON members (id, organization_id);

ALTER TABLE organization_settings
    ADD COLUMN IF NOT EXISTS xp_rate_milli integer NOT NULL DEFAULT 8000
        CHECK (xp_rate_milli BETWEEN 4000 AND 16000),
    ADD COLUMN IF NOT EXISTS xp_rate_updated_at timestamptz NOT NULL DEFAULT now();

-- ---------------------------------------------------------------------------
-- XP provenance ledger
-- ---------------------------------------------------------------------------

CREATE TABLE xp_events (
    id                  bigserial PRIMARY KEY,
    organization_id     uuid NOT NULL REFERENCES organizations(id),
    member_id           uuid NOT NULL,
    earned_delta        bigint NOT NULL DEFAULT 0,
    deterministic_delta bigint NOT NULL DEFAULT 0,
    kind                text NOT NULL CHECK (kind IN (
                            'GENESIS', 'BOUNTY_REWARD', 'EDUCATIONAL', 'GAMEPLAY',
                            'SCRATCH', 'CONVERSION', 'MARKET_SALE',
                            'COLLECTION_REWARD', 'REFUND', 'CORRECTION',
                            'EXPENDITURE', 'CRAFT', 'CUSTOMIZATION',
                            'DIRECT_PURCHASE', 'PULL')),
    description         text NOT NULL DEFAULT '',
    reference_type      text NOT NULL DEFAULT '',
    reference_id        uuid,
    created_by          uuid,
    created_at          timestamptz NOT NULL DEFAULT now(),
    CHECK (earned_delta <> 0 OR deterministic_delta <> 0),
    FOREIGN KEY (member_id, organization_id)
        REFERENCES members (id, organization_id)
);
CREATE INDEX xp_events_member_idx
    ON xp_events (organization_id, member_id, id DESC);
CREATE UNIQUE INDEX xp_events_genesis_once_idx
    ON xp_events (organization_id, member_id) WHERE kind = 'GENESIS';
CREATE UNIQUE INDEX xp_events_bounty_once_idx
    ON xp_events (organization_id, reference_type, reference_id)
    WHERE kind = 'BOUNTY_REWARD' AND reference_id IS NOT NULL;
CREATE UNIQUE INDEX xp_events_collection_once_idx
    ON xp_events (organization_id, reference_type, reference_id)
    WHERE kind = 'COLLECTION_REWARD' AND reference_id IS NOT NULL;
CREATE TRIGGER xp_events_immutable
    BEFORE UPDATE OR DELETE ON xp_events
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();
CREATE TRIGGER xp_events_truncate_guard
    BEFORE TRUNCATE ON xp_events
    FOR EACH STATEMENT EXECUTE FUNCTION forbid_mutation();

CREATE TABLE xp_balances (
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL,
    earned          bigint NOT NULL DEFAULT 0 CHECK (earned >= 0),
    deterministic   bigint NOT NULL DEFAULT 0 CHECK (deterministic >= 0),
    updated_at      timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (organization_id, member_id),
    FOREIGN KEY (member_id, organization_id)
        REFERENCES members (id, organization_id)
);

CREATE OR REPLACE FUNCTION apply_xp_event() RETURNS trigger AS $$
DECLARE
    earned_after bigint;
    deterministic_after bigint;
BEGIN
    INSERT INTO xp_balances (organization_id, member_id, earned, deterministic)
    VALUES (NEW.organization_id, NEW.member_id, NEW.earned_delta,
            NEW.deterministic_delta)
    ON CONFLICT (organization_id, member_id) DO UPDATE
        SET earned = xp_balances.earned + EXCLUDED.earned,
            deterministic = xp_balances.deterministic + EXCLUDED.deterministic,
            updated_at = now()
    RETURNING earned, deterministic INTO earned_after, deterministic_after;
    IF earned_after < 0 OR deterministic_after < 0 THEN
        RAISE EXCEPTION 'XP balance may not become negative'
            USING ERRCODE = 'check_violation';
    END IF;
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER xp_events_apply
    AFTER INSERT ON xp_events
    FOR EACH ROW EXECUTE FUNCTION apply_xp_event();

-- Verified experience is a credential, never spendable XP.
CREATE TABLE verified_experience_events (
    id              bigserial PRIMARY KEY,
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL,
    delta           bigint NOT NULL CHECK (delta <> 0),
    source          text NOT NULL,
    reference_type  text NOT NULL DEFAULT '',
    reference_id    uuid,
    description     text NOT NULL DEFAULT '',
    created_at      timestamptz NOT NULL DEFAULT now(),
    FOREIGN KEY (member_id, organization_id)
        REFERENCES members (id, organization_id)
);
CREATE INDEX verified_experience_events_member_idx
    ON verified_experience_events (organization_id, member_id, id DESC);
CREATE UNIQUE INDEX verified_experience_bounty_once_idx
    ON verified_experience_events (organization_id, reference_type, reference_id)
    WHERE reference_type = 'REWARD_GRANT' AND reference_id IS NOT NULL;
CREATE TRIGGER verified_experience_events_immutable
    BEFORE UPDATE OR DELETE ON verified_experience_events
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();

CREATE TABLE verified_experience (
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL,
    total           bigint NOT NULL DEFAULT 0 CHECK (total >= 0),
    updated_at      timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (organization_id, member_id),
    FOREIGN KEY (member_id, organization_id)
        REFERENCES members (id, organization_id)
);

CREATE OR REPLACE FUNCTION apply_verified_experience_event() RETURNS trigger AS $$
DECLARE
    total_after bigint;
BEGIN
    INSERT INTO verified_experience (organization_id, member_id, total)
    VALUES (NEW.organization_id, NEW.member_id, NEW.delta)
    ON CONFLICT (organization_id, member_id) DO UPDATE
        SET total = verified_experience.total + EXCLUDED.total,
            updated_at = now()
    RETURNING total INTO total_after;
    IF total_after < 0 THEN
        RAISE EXCEPTION 'verified experience may not become negative'
            USING ERRCODE = 'check_violation';
    END IF;
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER verified_experience_events_apply
    AFTER INSERT ON verified_experience_events
    FOR EACH ROW EXECUTE FUNCTION apply_verified_experience_event();

-- Managed conversion and its published audit trail.
CREATE TABLE xp_conversions (
    id                     uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id        uuid NOT NULL REFERENCES organizations(id),
    member_id              uuid NOT NULL,
    dc_amount_minor        bigint NOT NULL CHECK (dc_amount_minor > 0),
    rate_milli             integer NOT NULL CHECK (rate_milli BETWEEN 4000 AND 16000),
    xp_amount              bigint NOT NULL CHECK (xp_amount > 0),
    ledger_transaction_id  uuid NOT NULL REFERENCES ledger_transactions(id),
    xp_event_id            bigint NOT NULL REFERENCES xp_events(id),
    created_at             timestamptz NOT NULL DEFAULT now(),
    UNIQUE (xp_event_id),
    FOREIGN KEY (member_id, organization_id)
        REFERENCES members (id, organization_id)
);
CREATE INDEX xp_conversions_member_idx
    ON xp_conversions (organization_id, member_id, created_at DESC);

CREATE TABLE xp_rate_history (
    id                    bigserial PRIMARY KEY,
    organization_id       uuid NOT NULL REFERENCES organizations(id),
    previous_rate_milli   integer NOT NULL,
    rate_milli            integer NOT NULL CHECK (rate_milli BETWEEN 4000 AND 16000),
    reference_usd_micro   bigint NOT NULL DEFAULT 0,
    consumed_xp_28        bigint NOT NULL DEFAULT 0,
    issued_xp_28          bigint NOT NULL DEFAULT 0,
    reliable_data         boolean NOT NULL DEFAULT false,
    method_version        text NOT NULL DEFAULT '1',
    approved_by           uuid,
    note                  text NOT NULL DEFAULT '',
    effective_at          timestamptz NOT NULL DEFAULT now()
);
CREATE TRIGGER xp_rate_history_immutable
    BEFORE UPDATE OR DELETE ON xp_rate_history
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();

CREATE TABLE member_activations (
    organization_id       uuid NOT NULL REFERENCES organizations(id),
    member_id             uuid NOT NULL,
    ledger_transaction_id uuid NOT NULL REFERENCES ledger_transactions(id),
    xp_event_id           bigint NOT NULL REFERENCES xp_events(id),
    dc_amount_minor       bigint NOT NULL,
    xp_amount             bigint NOT NULL,
    activated_at          timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (organization_id, member_id),
    UNIQUE (ledger_transaction_id),
    UNIQUE (xp_event_id),
    FOREIGN KEY (member_id, organization_id)
        REFERENCES members (id, organization_id)
);

-- ---------------------------------------------------------------------------
-- Archive catalog and ownership
-- ---------------------------------------------------------------------------

CREATE TABLE archive_collections (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    code            text NOT NULL UNIQUE,
    name            text NOT NULL,
    description     text NOT NULL DEFAULT '',
    subject         text NOT NULL DEFAULT '',
    binder_theme    text NOT NULL DEFAULT 'foundations',
    sort_order      integer NOT NULL DEFAULT 0,
    active          boolean NOT NULL DEFAULT true,
    created_at      timestamptz NOT NULL DEFAULT now()
);

CREATE TABLE card_definitions (
    id                uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    collection_id     uuid NOT NULL REFERENCES archive_collections(id),
    code              text NOT NULL UNIQUE,
    name              text NOT NULL,
    rarity            text NOT NULL
                      CHECK (rarity IN ('COMMON','UNCOMMON','RARE','EPIC','LEGENDARY')),
    series            text NOT NULL DEFAULT '',
    category          text NOT NULL DEFAULT '',
    flavor_text       text NOT NULL DEFAULT '',
    knowledge_entry   text NOT NULL DEFAULT '',
    illustrator       text NOT NULL DEFAULT 'DCMS Studio',
    edition           text NOT NULL DEFAULT 'FIRST',
    art_style         text NOT NULL DEFAULT 'orbit',
    accent_color      text NOT NULL DEFAULT '#3255A4',
    featured          boolean NOT NULL DEFAULT false,
    pool_eligible     boolean NOT NULL DEFAULT true,
    tradable          boolean NOT NULL DEFAULT true,
    purchasable       boolean NOT NULL DEFAULT true,
    achievement_only  boolean NOT NULL DEFAULT false,
    creator_edition   boolean NOT NULL DEFAULT false,
    print_eligible    boolean NOT NULL DEFAULT false,
    physical_enabled  boolean NOT NULL DEFAULT false,
    direct_price_xp   bigint NOT NULL DEFAULT 100 CHECK (direct_price_xp > 0),
    fragment_yield    integer NOT NULL DEFAULT 1 CHECK (fragment_yield > 0),
    craft_fragments   integer NOT NULL DEFAULT 3 CHECK (craft_fragments > 0),
    craft_xp          bigint NOT NULL DEFAULT 30 CHECK (craft_xp > 0),
    content_version   integer NOT NULL DEFAULT 1,
    published_at      timestamptz NOT NULL DEFAULT now(),
    created_at        timestamptz NOT NULL DEFAULT now(),
    CHECK (NOT achievement_only OR NOT purchasable),
    CHECK (NOT creator_edition OR NOT tradable)
);
CREATE INDEX card_definitions_pool_idx
    ON card_definitions (collection_id, rarity, name);
CREATE INDEX card_definitions_pool_search_idx
    ON card_definitions (rarity, featured) WHERE pool_eligible;

CREATE TABLE card_instances (
    id                  uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id     uuid NOT NULL REFERENCES organizations(id),
    definition_id       uuid NOT NULL REFERENCES card_definitions(id),
    owner_member_id     uuid NOT NULL,
    edition             text NOT NULL DEFAULT 'FIRST',
    treatment           text NOT NULL DEFAULT 'STANDARD'
                        CHECK (treatment IN ('STANDARD','INSCRIPTION','FRAME',
                                             'REFINED','FOIL','ENGRAVED',
                                             'MASTERWORK','ILLUMINATED')),
    inscription         text NOT NULL DEFAULT '',
    acquired_via        text NOT NULL
                        CHECK (acquired_via IN ('PULL','PURCHASE','CRAFT',
                                                'VOUCHER','REWARD','SCRATCH',
                                                'MARKET','SWAP','COMMEMORATIVE',
                                                'SEED')),
    acquisition_reference uuid,
    locked              boolean NOT NULL DEFAULT false,
    acquired_at         timestamptz NOT NULL DEFAULT now(),
    destroyed_at        timestamptz,
    FOREIGN KEY (owner_member_id, organization_id)
        REFERENCES members (id, organization_id)
);
CREATE INDEX card_instances_owner_idx
    ON card_instances (organization_id, owner_member_id, definition_id)
    WHERE destroyed_at IS NULL;
CREATE INDEX card_instances_definition_idx ON card_instances (definition_id);
CREATE INDEX card_instances_unlocked_idx
    ON card_instances (organization_id, owner_member_id)
    WHERE NOT locked AND destroyed_at IS NULL;

CREATE TABLE card_instance_events (
    id              bigserial PRIMARY KEY,
    organization_id uuid NOT NULL REFERENCES organizations(id),
    instance_id     uuid NOT NULL REFERENCES card_instances(id),
    event_type      text NOT NULL CHECK (event_type IN (
                        'ACQUIRED','LISTED','UNLISTED','SOLD','TRADED',
                        'DISMANTLED','CUSTOMIZED','GRANTED')),
    actor_member_id uuid,
    counterparty_member_id uuid,
    note            text NOT NULL DEFAULT '',
    created_at      timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX card_instance_events_instance_idx
    ON card_instance_events (instance_id, id);
CREATE TRIGGER card_instance_events_immutable
    BEFORE UPDATE OR DELETE ON card_instance_events
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();

CREATE TABLE pull_counters (
    organization_id       uuid NOT NULL REFERENCES organizations(id),
    member_id             uuid NOT NULL,
    rare_misses           integer NOT NULL DEFAULT 0 CHECK (rare_misses >= 0),
    epic_misses           integer NOT NULL DEFAULT 0 CHECK (epic_misses >= 0),
    legendary_misses      integer NOT NULL DEFAULT 0 CHECK (legendary_misses >= 0),
    pending_featured_common    boolean NOT NULL DEFAULT false,
    pending_featured_uncommon  boolean NOT NULL DEFAULT false,
    pending_featured_rare      boolean NOT NULL DEFAULT false,
    pending_featured_epic      boolean NOT NULL DEFAULT false,
    pending_featured_legendary boolean NOT NULL DEFAULT false,
    ordinary_pulls        integer NOT NULL DEFAULT 0 CHECK (ordinary_pulls >= 0),
    updated_at            timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (organization_id, member_id),
    FOREIGN KEY (member_id, organization_id)
        REFERENCES members (id, organization_id)
);

CREATE TABLE archive_pulls (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL,
    batch_size      integer NOT NULL CHECK (batch_size IN (1, 5, 10)),
    xp_cost         bigint NOT NULL CHECK (xp_cost > 0),
    created_at      timestamptz NOT NULL DEFAULT now(),
    FOREIGN KEY (member_id, organization_id)
        REFERENCES members (id, organization_id)
);
CREATE INDEX archive_pulls_member_idx
    ON archive_pulls (organization_id, member_id, created_at DESC);

CREATE TABLE archive_pull_outcomes (
    id                     uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id        uuid NOT NULL REFERENCES organizations(id),
    pull_id                uuid NOT NULL REFERENCES archive_pulls(id),
    ordinal                integer NOT NULL CHECK (ordinal > 0),
    card_definition_id     uuid NOT NULL REFERENCES card_definitions(id),
    card_instance_id       uuid NOT NULL REFERENCES card_instances(id),
    rarity                 text NOT NULL,
    featured               boolean NOT NULL DEFAULT false,
    guarantee              text NOT NULL DEFAULT '',
    rare_misses_after      integer NOT NULL,
    epic_misses_after      integer NOT NULL,
    legendary_misses_after integer NOT NULL,
    created_at             timestamptz NOT NULL DEFAULT now(),
    UNIQUE (pull_id, ordinal)
);
CREATE INDEX archive_pull_outcomes_member_idx
    ON archive_pull_outcomes (organization_id, created_at DESC);

CREATE TABLE selection_vouchers (
    id                   uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id      uuid NOT NULL REFERENCES organizations(id),
    member_id            uuid NOT NULL,
    milestone_pull_count integer NOT NULL CHECK (milestone_pull_count > 0),
    issued_at            timestamptz NOT NULL DEFAULT now(),
    redeemed_at          timestamptz,
    redeemed_instance_id uuid REFERENCES card_instances(id),
    UNIQUE (organization_id, member_id, milestone_pull_count),
    FOREIGN KEY (member_id, organization_id)
        REFERENCES members (id, organization_id)
);

CREATE TABLE fragment_events (
    id              bigserial PRIMARY KEY,
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL,
    delta           integer NOT NULL CHECK (delta <> 0),
    kind            text NOT NULL CHECK (kind IN (
                        'DISMANTLE','SCRATCH','CRAFT','REWARD','CORRECTION')),
    reference_type  text NOT NULL DEFAULT '',
    reference_id    uuid,
    created_at      timestamptz NOT NULL DEFAULT now(),
    FOREIGN KEY (member_id, organization_id)
        REFERENCES members (id, organization_id)
);
CREATE INDEX fragment_events_member_idx
    ON fragment_events (organization_id, member_id, id DESC);
CREATE TRIGGER fragment_events_immutable
    BEFORE UPDATE OR DELETE ON fragment_events
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();

CREATE TABLE fragment_balances (
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL,
    fragments       integer NOT NULL DEFAULT 0 CHECK (fragments >= 0),
    updated_at      timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (organization_id, member_id),
    FOREIGN KEY (member_id, organization_id)
        REFERENCES members (id, organization_id)
);

CREATE OR REPLACE FUNCTION apply_fragment_event() RETURNS trigger AS $$
DECLARE
    fragments_after integer;
BEGIN
    INSERT INTO fragment_balances (organization_id, member_id, fragments)
    VALUES (NEW.organization_id, NEW.member_id, NEW.delta)
    ON CONFLICT (organization_id, member_id) DO UPDATE
        SET fragments = fragment_balances.fragments + EXCLUDED.fragments,
            updated_at = now()
    RETURNING fragments INTO fragments_after;
    IF fragments_after < 0 THEN
        RAISE EXCEPTION 'fragment balance may not become negative'
            USING ERRCODE = 'check_violation';
    END IF;
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE TRIGGER fragment_events_apply
    AFTER INSERT ON fragment_events
    FOR EACH ROW EXECUTE FUNCTION apply_fragment_event();

CREATE TABLE collection_milestones (
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL,
    collection_id   uuid NOT NULL REFERENCES archive_collections(id),
    percent         integer NOT NULL CHECK (percent IN (25, 50, 75, 100)),
    xp_awarded      bigint NOT NULL DEFAULT 0,
    instance_id     uuid REFERENCES card_instances(id),
    awarded_at      timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (organization_id, member_id, collection_id, percent),
    FOREIGN KEY (member_id, organization_id)
        REFERENCES members (id, organization_id)
);

CREATE TABLE member_decorations (
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL,
    code            text NOT NULL,
    label           text NOT NULL DEFAULT '',
    source          text NOT NULL DEFAULT '',
    awarded_at      timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (organization_id, member_id, code),
    FOREIGN KEY (member_id, organization_id)
        REFERENCES members (id, organization_id)
);

CREATE TABLE wishlists (
    organization_id    uuid NOT NULL REFERENCES organizations(id),
    member_id          uuid NOT NULL,
    card_definition_id uuid NOT NULL REFERENCES card_definitions(id),
    created_at         timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (organization_id, member_id, card_definition_id),
    FOREIGN KEY (member_id, organization_id)
        REFERENCES members (id, organization_id)
);

-- ---------------------------------------------------------------------------
-- Card marketplace
-- ---------------------------------------------------------------------------

CREATE TABLE card_listings (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    seller_member_id uuid NOT NULL,
    instance_id     uuid NOT NULL REFERENCES card_instances(id),
    price_xp        bigint NOT NULL CHECK (price_xp > 0),
    status          text NOT NULL DEFAULT 'ACTIVE'
                    CHECK (status IN ('ACTIVE','SOLD','CANCELLED')),
    buyer_member_id uuid,
    fee_xp          bigint,
    seller_xp       bigint,
    created_at      timestamptz NOT NULL DEFAULT now(),
    sold_at         timestamptz,
    FOREIGN KEY (seller_member_id, organization_id)
        REFERENCES members (id, organization_id)
);
CREATE UNIQUE INDEX card_listings_active_instance_idx
    ON card_listings (instance_id) WHERE status = 'ACTIVE';
CREATE INDEX card_listings_market_idx
    ON card_listings (organization_id, status, price_xp, created_at)
    WHERE status = 'ACTIVE';
CREATE INDEX card_listings_seller_idx
    ON card_listings (organization_id, seller_member_id, created_at DESC);

CREATE TABLE card_offers (
    id               uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id  uuid NOT NULL REFERENCES organizations(id),
    instance_id      uuid NOT NULL REFERENCES card_instances(id),
    buyer_member_id  uuid NOT NULL,
    price_xp         bigint NOT NULL CHECK (price_xp > 0),
    status           text NOT NULL DEFAULT 'PENDING'
                     CHECK (status IN ('PENDING','ACCEPTED','REJECTED',
                                       'WITHDRAWN','COUNTERED')),
    offer_type       text NOT NULL DEFAULT 'BUYER_OFFER'
                     CHECK (offer_type IN ('BUYER_OFFER','SELLER_COUNTER')),
    counter_price_xp bigint CHECK (counter_price_xp IS NULL OR counter_price_xp > 0),
    parent_offer_id  uuid REFERENCES card_offers(id),
    created_at       timestamptz NOT NULL DEFAULT now(),
    resolved_at      timestamptz,
    FOREIGN KEY (buyer_member_id, organization_id)
        REFERENCES members (id, organization_id)
);
CREATE INDEX card_offers_pending_idx
    ON card_offers (organization_id, status, created_at DESC)
    WHERE status = 'PENDING';

CREATE TABLE card_swaps (
    id                    uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id       uuid NOT NULL REFERENCES organizations(id),
    initiator_member_id   uuid NOT NULL,
    recipient_member_id   uuid NOT NULL,
    offered_instance_id   uuid NOT NULL REFERENCES card_instances(id),
    requested_instance_id uuid NOT NULL REFERENCES card_instances(id),
    status                text NOT NULL DEFAULT 'PENDING'
                          CHECK (status IN ('PENDING','ACCEPTED','REJECTED',
                                            'WITHDRAWN')),
    created_at            timestamptz NOT NULL DEFAULT now(),
    resolved_at           timestamptz,
    CHECK (initiator_member_id <> recipient_member_id),
    CHECK (offered_instance_id <> requested_instance_id),
    FOREIGN KEY (initiator_member_id, organization_id)
        REFERENCES members (id, organization_id),
    FOREIGN KEY (recipient_member_id, organization_id)
        REFERENCES members (id, organization_id)
);
CREATE UNIQUE INDEX card_swaps_pending_instance_idx
    ON card_swaps (offered_instance_id) WHERE status = 'PENDING';

-- ---------------------------------------------------------------------------
-- Scratch cards
-- ---------------------------------------------------------------------------

CREATE TABLE scratch_entitlements (
    id                 uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id    uuid NOT NULL REFERENCES organizations(id),
    member_id          uuid NOT NULL,
    week_start         date NOT NULL,
    status             text NOT NULL DEFAULT 'ISSUED'
                       CHECK (status IN ('ISSUED','REVEALED')),
    outcome_type       text CHECK (outcome_type IN (
                           'XP','FRAGMENTS','TREATMENT','DECORATION',
                           'COMMEMORATIVE')),
    outcome_xp         bigint NOT NULL DEFAULT 0,
    outcome_fragments  integer NOT NULL DEFAULT 0,
    outcome_treatment  text NOT NULL DEFAULT '',
    outcome_instance_id uuid REFERENCES card_instances(id),
    revealed_at        timestamptz,
    created_at         timestamptz NOT NULL DEFAULT now(),
    UNIQUE (organization_id, member_id, week_start),
    FOREIGN KEY (member_id, organization_id)
        REFERENCES members (id, organization_id)
);

-- ---------------------------------------------------------------------------
-- Achievements
-- ---------------------------------------------------------------------------

CREATE TABLE achievements (
    code              text PRIMARY KEY,
    name              text NOT NULL,
    description       text NOT NULL,
    category          text NOT NULL DEFAULT 'CONTRIBUTION',
    auto_type         text CHECK (auto_type IS NULL OR auto_type IN (
                          'FIRST_CONTRIBUTION','FIRST_PULL','FIRST_SCRATCH',
                          'FIRST_SALE','FIRST_CRAFT','PULLS_100','LEVEL_5',
                          'LEVEL_10','COLLECTION_25','COLLECTION_100',
                          'MASTER_TRACK','MANUAL')),
    threshold         integer NOT NULL DEFAULT 0,
    card_code         text REFERENCES card_definitions(code),
    content_version   integer NOT NULL DEFAULT 1,
    active            boolean NOT NULL DEFAULT true
);

CREATE TABLE member_achievements (
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL,
    code            text NOT NULL REFERENCES achievements(code),
    evidence        text NOT NULL DEFAULT '',
    awarded_at      timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (organization_id, member_id, code),
    FOREIGN KEY (member_id, organization_id)
        REFERENCES members (id, organization_id)
);

-- ---------------------------------------------------------------------------
-- Notifications
-- ---------------------------------------------------------------------------

CREATE TABLE notifications (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL,
    kind            text NOT NULL,
    title           text NOT NULL,
    body            text NOT NULL DEFAULT '',
    reference_type  text NOT NULL DEFAULT '',
    reference_id    uuid,
    read_at         timestamptz,
    created_at      timestamptz NOT NULL DEFAULT now(),
    FOREIGN KEY (member_id, organization_id)
        REFERENCES members (id, organization_id)
);
CREATE INDEX notifications_member_idx
    ON notifications (organization_id, member_id, created_at DESC);
CREATE INDEX notifications_unread_idx
    ON notifications (organization_id, member_id)
    WHERE read_at IS NULL;
