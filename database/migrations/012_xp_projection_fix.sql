-- Projection triggers must support negative deltas. Inserting a negative
-- starting row violated the non-negative check before ON CONFLICT could add
-- the delta to an existing balance. Update first, insert only when absent.

CREATE OR REPLACE FUNCTION apply_xp_event() RETURNS trigger AS $$
DECLARE
    earned_after bigint;
    deterministic_after bigint;
BEGIN
    UPDATE xp_balances
       SET earned = earned + NEW.earned_delta,
           deterministic = deterministic + NEW.deterministic_delta,
           updated_at = now()
     WHERE organization_id = NEW.organization_id
       AND member_id = NEW.member_id
    RETURNING earned, deterministic INTO earned_after, deterministic_after;
    IF NOT FOUND THEN
        INSERT INTO xp_balances (organization_id, member_id, earned, deterministic)
        VALUES (NEW.organization_id, NEW.member_id, NEW.earned_delta,
                NEW.deterministic_delta)
        RETURNING earned, deterministic INTO earned_after, deterministic_after;
    END IF;
    IF earned_after < 0 OR deterministic_after < 0 THEN
        RAISE EXCEPTION 'XP balance may not become negative'
            USING ERRCODE = 'check_violation';
    END IF;
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE OR REPLACE FUNCTION apply_verified_experience_event() RETURNS trigger AS $$
DECLARE
    total_after bigint;
BEGIN
    UPDATE verified_experience
       SET total = total + NEW.delta,
           updated_at = now()
     WHERE organization_id = NEW.organization_id
       AND member_id = NEW.member_id
    RETURNING total INTO total_after;
    IF NOT FOUND THEN
        INSERT INTO verified_experience (organization_id, member_id, total)
        VALUES (NEW.organization_id, NEW.member_id, NEW.delta)
        RETURNING total INTO total_after;
    END IF;
    IF total_after < 0 THEN
        RAISE EXCEPTION 'verified experience may not become negative'
            USING ERRCODE = 'check_violation';
    END IF;
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE OR REPLACE FUNCTION apply_fragment_event() RETURNS trigger AS $$
DECLARE
    fragments_after integer;
BEGIN
    UPDATE fragment_balances
       SET fragments = fragments + NEW.delta,
           updated_at = now()
     WHERE organization_id = NEW.organization_id
       AND member_id = NEW.member_id
    RETURNING fragments INTO fragments_after;
    IF NOT FOUND THEN
        INSERT INTO fragment_balances (organization_id, member_id, fragments)
        VALUES (NEW.organization_id, NEW.member_id, NEW.delta)
        RETURNING fragments INTO fragments_after;
    END IF;
    IF fragments_after < 0 THEN
        RAISE EXCEPTION 'fragment balance may not become negative'
            USING ERRCODE = 'check_violation';
    END IF;
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;
