import type { Numeric } from "./format";

export interface Member {
  id?: string;
  username: string;
  display_name?: string;
  status?: string;
  mfa_enabled?: boolean;
  password_change_required?: boolean;
  roles?: string[];
  organization?: Organization | null;
}

export interface Organization {
  name?: string;
  slug?: string;
  deployment_profile?: string;
}

export interface MeResponse {
  member: Member;
  csrf_token: string;
  roles?: string[];
  organization?: Organization | null;
}

export interface Wallet {
  id: string;
  kind: string;
  balance: Numeric;
  currency?: string;
}

export interface WalletList {
  items: Wallet[];
  total: Numeric;
}

export interface LedgerEntry {
  wallet_id: string;
  amount: Numeric;
}

export interface Transaction {
  id: string;
  kind: string;
  description?: string;
  created_at: string;
  entries?: LedgerEntry[];
  counterparty?: unknown;
}

export interface TransactionList {
  items: Transaction[];
  total: Numeric;
}

export interface BookLevel {
  price: Numeric;
  quantity: Numeric;
}

export interface OrderBook {
  bids?: BookLevel[];
  asks?: BookLevel[];
  last_price?: Numeric | null;
  vwap?: Numeric | null;
}

export interface Market {
  id: string;
  code?: string;
  title: string;
  category?: string;
  unit?: string;
  reference_usd_cents?: Numeric;
  active?: boolean;
}

export interface Holding {
  quantity?: Numeric;
}

export interface Order {
  id: string;
  market_id?: string;
  side?: string;
  price?: Numeric;
  quantity?: Numeric;
  remaining?: Numeric;
  status?: string;
  created_at?: string;
}

export interface Trade {
  id?: string;
  price?: Numeric;
  quantity?: Numeric;
  created_at?: string;
}

export interface RubricCriterion {
  name: string;
  weight?: Numeric;
}

export interface BountyRubric {
  criteria?: RubricCriterion[];
}

export interface Bounty {
  id: string;
  title: string;
  description?: string;
  objective?: string;
  deliverables?: string;
  acceptance_criteria?: string;
  category?: string;
  difficulty?: string;
  reward_min?: Numeric;
  reward_max?: Numeric;
  deadline?: string | null;
  registration_deadline?: string | null;
  max_team_size?: Numeric;
  status: string;
  reviewer_username?: string;
  rubric?: BountyRubric;
  created_at?: string;
}

export interface Submission {
  id: string;
  milestone_id?: string | null;
  content?: string;
  status?: string;
  member_username?: string;
  created_at?: string;
}

export interface BountyMilestone {
  id: string;
  bounty_id?: string;
  ordinal?: Numeric;
  title: string;
  deliverables?: string;
  acceptance_criteria?: string;
  deadline?: string | null;
  amount_minor?: Numeric;
  status?: string;
  submission_id?: string | null;
  settled_at?: string | null;
}

export interface BountyTeamMember {
  member_id: string;
  username?: string;
  display_name?: string;
  is_leader?: boolean;
  share_bps?: Numeric;
  status?: string;
  allocation_accepted?: boolean;
  allocation_accepted_at?: string | null;
  requested_at?: string | null;
  joined_at?: string | null;
}

export interface BountyTeam {
  bounty_id?: string;
  max_team_size?: Numeric;
  registration_deadline?: string | null;
  members?: BountyTeamMember[];
  active_count?: Numeric;
  seats_available?: Numeric;
  total_share_bps?: Numeric;
  allocation_accepted?: boolean;
  can_manage?: boolean;
  viewer_joined?: boolean;
  viewer_pending?: boolean;
  viewer_is_leader?: boolean;
  viewer_share_bps?: Numeric;
  viewer_allocation_accepted?: boolean;
}

export interface BountyDetail {
  bounty?: Bounty;
  submissions?: Submission[];
  milestones?: BountyMilestone[];
  team?: BountyTeam;
}

export interface Proposal {
  id: string;
  kind: string;
  category: string;
  status: string;
  title: string;
  rationale?: string;
  financial_impact?: string;
  supply_change?: string;
  purchasing_power_impact?: string;
  amount?: Numeric | null;
  recipient_username?: string;
  proposer_username?: string;
  voting_starts_at?: string;
  voting_ends_at?: string;
  effective_at?: string;
  decision_note?: string;
  created_at?: string;
}

export interface Asset {
  id: string;
  name: string;
  description?: string;
  category: string;
  ownership_status?: string;
  condition_grade?: string;
  quantity?: Numeric;
  custodian?: string;
  location?: string;
  fair_market_value_usd_cents?: Numeric;
  liquidation_value_usd_cents?: Numeric;
  acquisition_cost_usd_cents?: Numeric;
  simulated?: boolean;
  status?: string;
  created_at?: string;
}

export interface Auction {
  id: string;
  asset_id?: string;
  asset_name?: string;
  asset_category?: string;
  reserve_price?: Numeric;
  min_increment?: Numeric;
  starts_at?: string;
  ends_at?: string;
  status: string;
  winning_bid?: Numeric | null;
  winner_username?: string;
  bid_count?: Numeric;
  highest_bid?: Numeric;
  created_at?: string;
}

export interface AuctionBid {
  id?: string;
  bidder_id?: string;
  bidder_username?: string;
  amount: Numeric;
  status?: string;
  created_at?: string;
}

export interface AuctionDetail {
  auction?: Auction;
  asset?: Asset | null;
  bids?: AuctionBid[];
}

export interface IndexSnapshot {
  observation_count?: Numeric;
  category_count?: Numeric;
  member_count?: Numeric;
  stale?: boolean;
  dcpi_usd_cents_per_dc?: Numeric | null;
  fisher_index_bps?: Numeric | null;
  vwap_minor?: Numeric | null;
  twap_minor?: Numeric | null;
  computed_at?: string;
}

export interface IndexResponse {
  snapshot?: IndexSnapshot | null;
  basket?: unknown;
  observations?: unknown[];
  reason?: string;
}

export interface Complaint {
  id?: string;
  subject?: string;
  body?: string;
  status?: string;
  member_id?: string;
  member_username?: string;
  resolution?: string;
  resolved_by?: string | null;
  resolved_by_username?: string | null;
  created_at?: string;
  resolved_at?: string | null;
}

export interface Disclosure {
  id?: string;
  version?: Numeric;
  title?: string;
  body?: string;
  effective_at?: string;
  created_at?: string;
}

export interface DisclosureList {
  items?: Disclosure[];
}

export interface PrivacyDeletionResponse {
  complaint_id?: string;
  status?: string;
  notice?: string;
}
