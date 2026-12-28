-- Force a password change after an administrator issues a temporary password.

ALTER TABLE "members" ADD COLUMN "must_change_password" INTEGER NOT NULL DEFAULT 0;
