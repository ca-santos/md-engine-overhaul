-- Performance Overhaul Defines for HOI4 / Millennium Dawn
-- Tuned intervals for AI evaluation, supply, trade routing, and theater management

NDefines.NAI.AI_UPDATE_ROLES_FREQUENCY_HOURS = 96               -- Base 48: reduces division role re-evaluations across all countries
NDefines.NAI.AI_NAVAL_GOALS_UPDATE_FREQUENCY_DAYS = 14          -- Base 7: reduces AI naval mission/objective recomputations
NDefines.NAI.AIFC_UPDATE_FREQUENCY_DAYS = 14                    -- Base 5: AI Force Concentration logic frequency
NDefines.NAI.AIFC_PATH_MAX_COST = 4.0                           -- Base 7.0: limits expensive large-area graph evaluations
NDefines.NAI.RAIDS_CREATE_FREQUENCY_DAYS = 14                   -- Base 7: AI missile and strategic raid creation sweep
NDefines.NAI.MAX_STATE_TARGETS_TO_EVALUATE_PER_HOUR = 10        -- Base 50: relieves hourly tick state target evaluation
NDefines.NAI.MAX_DETECTED_TARGETS_PER_HOUR = 1                  -- Base 1: keeps cross-country target detection fast
NDefines.NAI.UPDATE_SUPPLY_BOTTLENECKS_FREQUENCY_HOURS = 336    -- Base 168: halves expensive global supply bottleneck searches
NDefines.NAI.UPDATE_SUPPLY_MOTORIZATION_FREQUENCY_HOURS = 168   -- Base 52: supply motorization rechecks weekly instead of every 2 days
NDefines.NAI.DAYS_BETWEEN_AIR_PRIORITIES_UPDATE = 14            -- Base 4: updates air wing priorities every 2 weeks
NDefines.NAI.EQUIPMENT_MARKET_UPDATE_FREQUENCY_DAYS = 30        -- Base 11: relaxes international market AI evaluation interval
NDefines.NAI.DAYS_BETWEEN_CHECK_BEST_TEMPLATE = 30              -- Base 7: relaxes division template recheck interval
NDefines.NAI.DAYS_BETWEEN_CHECK_BEST_EQUIPMENT = 30             -- Base 7: relaxes equipment upgrade check interval
NDefines.NAI.DAYS_BETWEEN_CHECK_BEST_DOCTRINE = 60              -- Base 30: doctrine recheck interval
NDefines.NAI.HOURS_BETWEEN_ENCIRCLEMENT_DISCOVERY = 168         -- Base 72: frontline encirclement pathfinding interval
NDefines.NAI.CONVOY_RAIDING_TARGET_RECALC_DAYS = 30             -- Base 15: naval convoy raiding target recalculation

NDefines.NAITheatre.AI_THEATRE_SEARCH_SUPPLY_NODE_MAX_DEPTH = 3 -- Base 5: reduces BFS search depth for units out of supply by >75%

NDefines.NGame.TRADE_ROUTE_RECALCULATE_FREQUENCY_DAYS = 4       -- Base 1: trade convoy route re-evaluation interval
NDefines.NMilitary.REINFORCEMENT_REQUEST_DAYS_FREQUENCY = 4     -- Base 1: army reinforcement request frequency
NDefines.NMilitary.ATTACHED_WINGS_ORDER_UPDATE_DAYS = 4         -- Base 1: updates attached wings order frequency
NDefines.NRaids.MAX_TARGETS_TO_UPDATE_PER_FRAME = 15            -- Base 100: limits raid map icon refresh rate per frame
