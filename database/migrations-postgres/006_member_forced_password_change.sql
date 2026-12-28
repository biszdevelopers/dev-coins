-- Force a password change after an administrator issues a temporary password.

ALTER TABLE "members" ADD COLUMN "must_change_password" boolean NOT NULL DEFAULT false;
