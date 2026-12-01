INSERT INTO roles (code, description) VALUES
    ('ADMIN', 'Club leadership: membership and operational administration'),
    ('DMC_MEMBER', 'DevCoin Monetary Council voting member'),
    ('EVALUATOR', 'Independent evaluator and audit reviewer'),
    ('MARKET_ADMIN', 'Marketplace moderation and listing administration'),
    ('BOUNTY_REVIEWER', 'Educational submission reviewer'),
    ('AUDITOR', 'Read-only access to complete financial and governance history'),
    ('MEMBER', 'Ordinary member')
ON CONFLICT (code) DO UPDATE SET description = EXCLUDED.description;
