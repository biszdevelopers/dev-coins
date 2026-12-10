-- Additional card-market integrity signal.

ALTER TABLE abuse_flags DROP CONSTRAINT IF EXISTS abuse_flags_kind_check;
ALTER TABLE abuse_flags ADD CONSTRAINT abuse_flags_kind_check CHECK (kind IN (
    'DUPLICATE_EVIDENCE', 'CIRCULAR_TRANSFER', 'RAPID_CARD_RESALE',
    'CIRCULAR_CARD_TRADE'));
