-- Performance Overhaul Defines for HOI4 / Millennium Dawn
-- Tuned intervals for AI evaluation, supply, and trade routing

NDefines.NAI.AI_UPDATE_ROLES_FREQUENCY_HOURS = 96               -- Base 48: reduces division role re-evaluations across all countries
NDefines.NAI.AI_NAVAL_GOALS_UPDATE_FREQUENCY_DAYS = 14          -- Base 7: reduces AI naval mission/objective recomputations
NDefines.NAI.AIFC_UPDATE_FREQUENCY_DAYS = 10                    -- Base 5: AI Force Concentration logic frequency
NDefines.NAI.AIFC_PATH_MAX_COST = 5.0                           -- Base 7.0: limits expensive large-area graph evaluations
NDefines.NAI.RAIDS_CREATE_FREQUENCY_DAYS = 14                   -- Base 7: AI missile and strategic raid creation sweep
NDefines.NAI.MAX_STATE_TARGETS_TO_EVALUATE_PER_HOUR = 20        -- Base 50: relieves hourly tick state target evaluation
NDefines.NAI.MAX_DETECTED_TARGETS_PER_HOUR = 1                  -- Base 1: keeps cross-country target detection fast
NDefines.NGame.TRADE_ROUTE_RECALCULATE_FREQUENCY_DAYS = 3       -- Base 1: trade convoy route re-evaluation interval
NDefines.NMilitary.REINFORCEMENT_REQUEST_DAYS_FREQUENCY = 3     -- Base 1: army reinforcement request frequency
NDefines.NMilitary.ATTACHED_WINGS_ORDER_UPDATE_DAYS = 3         -- Base 1: updates attached wings order frequency
NDefines.NRaids.MAX_TARGETS_TO_UPDATE_PER_FRAME = 25            -- Base 100: limits raid map icon refresh rate per frame
