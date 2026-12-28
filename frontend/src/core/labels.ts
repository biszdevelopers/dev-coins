export interface LabelInfo {
  label: string;
  description: string;
}

export var ROLE_INFO: { [code: string]: LabelInfo } = {
  ADMIN: {
    label: "Administrator",
    description:
      "Manages members, roles, sanctions, recovery, settings, and administrative records.",
  },
  MEMBER: {
    label: "Member",
    description:
      "Uses the club wallet, bounties, markets, learning features, and member services.",
  },
  DMC_MEMBER: {
    label: "Monetary Council member",
    description:
      "Votes on monetary proposals and approves issuance or retirement within the constitution.",
  },
  EVALUATOR: {
    label: "Evaluator",
    description:
      "Reviews bounty submissions, evidence, and evaluations assigned to them.",
  },
  MARKET_ADMIN: {
    label: "Market administrator",
    description: "Manages market reference data and exchange records.",
  },
  BOUNTY_REVIEWER: {
    label: "Bounty reviewer",
    description: "Reviews and judges bounty work and defences.",
  },
  AUDITOR: {
    label: "Auditor",
    description:
      "Reads operational records, reviews evidence, and checks audit and integrity information.",
  },
  ARCHIVE_ADMIN: {
    label: "Archive administrator",
    description: "Maintains Archive card definitions and related content.",
  },
  TREASURY_ADMIN: {
    label: "Treasury administrator",
    description:
      "Manages shop inventory, orders, procurement, and treasury records.",
  },
  APPEAL_REVIEWER: {
    label: "Appeal reviewer",
    description: "Reviews appeals and records decisions.",
  },
  MODERATOR: {
    label: "Moderator",
    description: "Reviews abuse flags and member conduct records.",
  },
};

export var STATUS_INFO: { [code: string]: LabelInfo } = {
  OPEN: { label: "Open", description: "This item is available for action." },
  CLOSED: { label: "Closed", description: "This item no longer accepts action." },
  ACTIVE: { label: "Active", description: "This item is currently in effect." },
  SUSPENDED: { label: "Suspended", description: "Access is paused until reinstated." },
  PENDING: { label: "Pending", description: "Waiting for a decision or action." },
  SUBMITTED: { label: "Submitted", description: "Sent and waiting for review." },
  APPROVED: { label: "Approved", description: "Accepted and ready for the next step." },
  REJECTED: { label: "Rejected", description: "Not accepted. Read the note for details." },
  DISMISSED: { label: "Dismissed", description: "Closed without further action." },
  UPHELD: { label: "Upheld", description: "The original decision was confirmed." },
  OVERTURNED: { label: "Overturned", description: "The original decision was replaced." },
  CANCELLED: { label: "Cancelled", description: "Stopped before completion." },
  COMPLETED: { label: "Completed", description: "Finished successfully." },
  EXPIRED: { label: "Expired", description: "The deadline has passed." },
  DRAFT: { label: "Draft", description: "Saved but not yet published." },
  PUBLISHED: { label: "Published", description: "Visible to other members." },
  ISSUED: { label: "Issued", description: "The code or record has been created." },
  USED: { label: "Used", description: "This one-time item has already been used." },
  REVOKED: { label: "Revoked", description: "Withdrawn before use." },
  EXECUTED: { label: "Executed", description: "The decision has been carried out." },
  QUEUED: { label: "Queued", description: "Waiting in line for processing." },
  REVIEWED: { label: "Reviewed", description: "A reviewer has checked this item." },
  DISPUTED: { label: "Disputed", description: "A problem was reported and needs resolution." },
  RESOLVED: { label: "Resolved", description: "The issue has been settled." },
  REFUNDED: { label: "Refunded", description: "The payment was returned." },
  DELIVERED: { label: "Delivered", description: "The item or service was handed over." },
  PAID: { label: "Paid", description: "The payment has been made." },
  QUARANTINED: { label: "Quarantined", description: "Held for review before it can be used." },
  CLEAN: { label: "Clean", description: "Passed the safety scan." },
  IN_PROGRESS: { label: "In progress", description: "Work has started but is not finished." },
  FAILED: { label: "Failed", description: "The attempt did not complete." },
  PENDING_REVIEW: { label: "Waiting for review", description: "A reviewer needs to check this." },
  CHANGES_REQUESTED: { label: "Changes requested", description: "The reviewer asked for edits." },
  AWAITING_DEFENCE: { label: "Defence requested", description: "The participant needs to answer questions." },
  PROVISIONAL: { label: "Provisional", description: "Temporary until confirmed." },
  FINAL: { label: "Final", description: "Confirmed and no longer provisional." },
  ARCHIVED: { label: "Archived", description: "Kept for records but no longer active." },
};

export var TERM_INFO: { [term: string]: LabelInfo } = {
  DC: {
    label: "DevCoin (DC)",
    description:
      "The club's internal reward unit. 1 DC is shown as 100 minor units. It is not cash.",
  },
  XP: {
    label: "Experience points (XP)",
    description:
      "Progress points earned through verified contributions and learning activities. XP does not convert back to DC.",
  },
  BPS: {
    label: "Basis points (bps)",
    description: "A share of 10,000. 100 bps is 1% and 1,000 bps is 10%.",
  },
  VWAP: {
    label: "Volume-weighted average price (VWAP)",
    description: "The average traded price, weighted by how much was traded.",
  },
  TWAP: {
    label: "Time-weighted average price (TWAP)",
    description: "The average price over time, reducing the effect of single trades.",
  },
  HAIRCUT: {
    label: "Value reduction (haircut)",
    description:
      "A safety discount subtracted from an item's estimated value. 1,000 bps means a 10% reduction.",
  },
  ESCROW: {
    label: "Escrow",
    description:
      "DC held safely by the system until both sides confirm that an order or service was completed.",
  },
  QUORUM: {
    label: "Quorum",
    description: "The minimum participation needed for a vote to count.",
  },
  ENVELOPE: {
    label: "Spending envelope",
    description:
      "A pre-approved limit for a category of rewards or spending. It is not a separate wallet.",
  },
  ISSUANCE: {
    label: "Issuance",
    description: "Creating new DC under a proposal approved through governance.",
  },
  RETIREMENT: {
    label: "Retirement",
    description: "Removing DC from circulation under a governance decision.",
  },
  DMC: {
    label: "DevCoin Monetary Council (DMC)",
    description: "The group that votes on monetary proposals and limits.",
  },
  DCPI: {
    label: "DevCoin Price Index (DCPI)",
    description: "The club's reference index built from recorded market observations.",
  },
  DEFENCE: {
    label: "Defence",
    description: "A participant's chance to answer questions before a final review decision.",
  },
  SANCTION: {
    label: "Sanction",
    description: "A recorded restriction or corrective action following a rule breach.",
  },
  APPEAL: {
    label: "Appeal",
    description: "A request for a decision to be reviewed again.",
  },
  MILESTONE: {
    label: "Milestone",
    description: "One agreed stage of a larger bounty or project.",
  },
  RECOVERY_CODE: {
    label: "Recovery code",
    description:
      "A one-time code issued by an administrator that lets a member choose a new password.",
  },
};

export function roleInfo(code: string): LabelInfo {
  return (
    ROLE_INFO[code] || {
      label: code,
      description: "Role assigned by the organization.",
    }
  );
}

export function statusInfo(code: string): LabelInfo | null {
  var normalized = code.replace(/\s+/g, "_").toUpperCase();
  return STATUS_INFO[normalized] || null;
}

export function termInfo(term: string): LabelInfo | null {
  return TERM_INFO[term.toUpperCase()] || null;
}

export function glossaryLink(term: string, text?: string): string {
  var label = text ? text : term;
  return (
    '<a href="/guide/glossary.html#' +
    encodeURIComponent(term.toLowerCase()) +
    '" target="_blank" rel="noopener">' +
    label +
    "</a>"
  );
}
