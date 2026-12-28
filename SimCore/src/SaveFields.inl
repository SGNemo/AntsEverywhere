// Automatisch erzeugt von tools/gen_save.py – nicht von Hand ändern. Eingebunden von SaveGame.cpp.
// Je Typ alle Felder, die in den Spielstand kommen, mit ihrem Namen.

template <typename V> static void Walk(GridInfo& o, V& v)
{
    v("size", o.size);
    v("cell", o.cell);
    v("origin", o.origin);
    v("chunks", o.chunks);
    v("gapLo", o.gapLo);
    v("gapHi", o.gapHi);
    v("tubeY", o.tubeY);
    v("tubeZ", o.tubeZ);
    v("tubeR", o.tubeR);
    v("roundR", o.roundR);
    v("roundD2", o.roundD2);
}
template <typename V> static void Walk(SoilSystem& o, V& v)
{
    v("Grid", o.Grid);
    v("Cells", o.Cells);
    v("Moisture", o.Moisture);
    v("HeightMap", o.HeightMap);
    v("Fill", o.Fill);
    v("InitialHeight", o.InitialHeight);
    v("StartSurface", o.StartSurface);
    v("ChunkDirty", o.ChunkDirty);
    v("ChunkActive", o.ChunkActive);
    v("ChunkLayers", o.ChunkLayers);
    v("Stats", o.Stats);
    v("SoilTop", o.SoilTop);
    v("chunkWet", o.chunkWet);
    v("chunkResult", o.chunkResult);
    v("columnDirty", o.columnDirty);
    v("chunkAirLayers", o.chunkAirLayers);
    v("seed", o.seed);
    v("WaterSource", o.WaterSource);
    v("WetZone", o.WetZone);
    v("SatBlock", o.SatBlock);
    v("sourceBrick", o.sourceBrick);
    v("satChanged", o.satChanged);
    v("wetZoneCount", o.wetZoneCount);
    v("hasSources", o.hasSources);
}
template <typename V> static void Walk(Ant& o, V& v)
{
    v("cell", o.cell);
    v("prev", o.prev);
    v("progress", o.progress);
    v("stepLength", o.stepLength);
    v("heading", o.heading);
    v("state", o.state);
    v("carryTime", o.carryTime);
    v("carriedMoisture", o.carriedMoisture);
    v("surfaceSteps", o.surfaceSteps);
    v("grains", o.grains);
    v("eagerness", o.eagerness);
    v("pace", o.pace);
    v("threshold", o.threshold);
    v("age", o.age);
    v("size", o.size);
    v("capacity", o.capacity);
    v("broodItem", o.broodItem);
    v("foodMem", o.foodMem);
    v("foodKnown", o.foodKnown);
    v("foodTrip", o.foodTrip);
    v("rng", o.rng);
}
template <typename V> static void Walk(Brood& o, V& v)
{
    v("cell", o.cell);
    v("stage", o.stage);
    v("age", o.age);
    v("worker", o.worker);
    v("carrier", o.carrier);
    v("care", o.care);
}
template <typename V> static void Walk(Corpse& o, V& v)
{
    v("cell", o.cell);
    v("state", o.state);
    v("age", o.age);
    v("size", o.size);
    v("carrier", o.carrier);
    v("last", o.last);
    v("moves", o.moves);
    v("laid", o.laid);
    v("spores", o.spores);
}
template <typename V> static void Walk(AntTask& o, V& v)
{
    v("task", o.task);
    v("asleep", o.asleep);
    v("zone", o.zone);
    v("since", o.since);
    v("outT", o.outT);
    v("moves", o.moves);
}
template <typename V> static void Walk(TaskZones& o, V& v)
{
    v("size", o.size);
}
template <typename V> static void Walk(AntOrder& o, V& v)
{
    v("kind", o.kind);
    v("walk", o.walk);
    v("field", o.field);
    v("stage", o.stage);
    v("item", o.item);
    v("target", o.target);
    v("time", o.time);
    v("wait", o.wait);
}
template <typename V> static void Walk(CrowdGrid& o, V& v)
{
    v("size", o.size);
}
template <typename V> static void Walk(AntSystem& o, V& v)
{
    v("FixedNest", o.FixedNest);
    v("NestAt", o.NestAt);
    v("Ants", o.Ants);
    v("BroodItems", o.BroodItems);
    v("DigPher", o.DigPher);
    v("TrailPher", o.TrailPher);
    v("BuildPher", o.BuildPher);
    v("PherBlocks", o.PherBlocks);
    v("Chambers", o.Chambers);
    v("ChamberShape", o.ChamberShape);
    v("ChamberInfo", o.ChamberInfo);
    v("DistOut", o.DistOut);
    v("DistRest", o.DistRest);
    v("DistBrood", o.DistBrood);
    v("DistFree", o.DistFree);
    v("DistStray", o.DistStray);
    v("DistPupa", o.DistPupa);
    v("ExitMark", o.ExitMark);
    v("Crowd", o.Crowd);
    v("CrowdTouched", o.CrowdTouched);
    v("Stats", o.Stats);
    v("FoodTrail", o.FoodTrail);
    v("Recruit", o.Recruit);
    v("Corpses", o.Corpses);
    v("Midden", o.Midden);
    v("TaskState", o.TaskState);
    v("CarryLoads", o.CarryLoads);
    v("TaskStim", o.TaskStim);
    v("StimOn", o.StimOn);
    v("ForagerRest", o.ForagerRest);
    v("WaitMap", o.WaitMap);
    v("RestLoad", o.RestLoad);
    v("Huddle", o.Huddle);
    v("hungryLarvae", o.hungryLarvae);
    v("TaskCount", o.TaskCount);
    v("ZoneDig", o.ZoneDig);
    v("ZoneBuild", o.ZoneBuild);
    v("TaskNeed", o.TaskNeed);
    v("QueenFed", o.QueenFed);
    v("Zones", o.Zones);
    v("Orders", o.Orders);
    v("FoodOn", o.FoodOn);
    v("CropCapacity", o.CropCapacity);
    v("tipRequest", o.tipRequest);
    v("CrowdGrid", o.CrowdGrid);
    v("NestEntrance", o.NestEntrance);
    v("SecondEntrance", o.SecondEntrance);
    v("SecondAnts", o.SecondAnts);
    v("SecondVolume", o.SecondVolume);
    v("SecondDemand", o.SecondDemand);
    v("SecondFound", o.SecondFound);
    v("settleWait", o.settleWait);
    v("DigDemand", o.DigDemand);
    v("SimTime", o.SimTime);
    v("EntrancesMissing", o.EntrancesMissing);
    v("Deepen", o.Deepen);
    v("soilTop", o.soilTop);
    v("queueOut", o.queueOut);
    v("queueRest", o.queueRest);
    v("queueBrood", o.queueBrood);
    v("queuePupa", o.queuePupa);
    v("queueStray", o.queueStray);
    v("queueFree", o.queueFree);
    v("queueLen", o.queueLen);
    v("grid", o.grid);
    v("seed", o.seed);
}
template <typename V> static void Walk(AntGait& o, V& v)
{
    v("dozed", o.dozed);
    v("mode", o.mode);
    v("timer", o.timer);
    v("jitter", o.jitter);
    v("ramp", o.ramp);
    v("speed", o.speed);
    v("hesitate", o.hesitate);
    v("onTrail", o.onTrail);
    v("mean", o.mean);
    v("tap", o.tap);
    v("groomSide", o.groomSide);
    v("rng", o.rng);
}
template <typename V> static void Walk(TrafficGrid& o, V& v)
{
    v("size", o.size);
}
template <typename V> static void Walk(Encounters::Last& o, V& v)
{
    v("who", o.who);
    v("at", o.at);
}
template <typename V> static void Walk(Encounters& o, V& v)
{
    v("Hold", o.Hold);
    v("Met", o.Met);
    v("Touched", o.Touched);
    v("last", o.last);
    v("now", o.now);
    v("tick", o.tick);
}
template <typename V> static void Walk(AntFood& o, V& v)
{
    v("crop", o.crop);
    v("reserve", o.reserve);
    v("partner", o.partner);
    v("role", o.role);
    v("timer", o.timer);
    v("rate", o.rate);
    v("cooldown", o.cooldown);
    v("alive", o.alive);
    v("climOut", o.climOut);
    v("climHeat", o.climHeat);
    v("climDays", o.climDays);
    v("climSoil", o.climSoil);
    v("seen", o.seen);
    v("rng", o.rng);
}
template <typename V> static void Walk(Nutrition& o, V& v)
{
    v("Food", o.Food);
    v("LarvaFood", o.LarvaFood);
    v("Sources", o.Sources);
    v("Stats", o.Stats);
    v("Protein", o.Protein);
    v("CropMolar", o.CropMolar);
    v("LarvaRest", o.LarvaRest);
    v("sourceTimer", o.sourceTimer);
    v("cellStart", o.cellStart);
    v("cellItems", o.cellItems);
    v("larvaStart", o.larvaStart);
    v("larvaItems", o.larvaItems);
    v("tick", o.tick);
    v("mask", o.mask);
    v("visit", o.visit);
    v("stampRef", o.stampRef);
    v("tender", o.tender);
    v("begHint", o.begHint);
}
template <typename V> static void Walk(AntMotion& o, V& v)
{
    v("Gait", o.Gait);
    v("Speed", o.Speed);
    v("Nearby", o.Nearby);
    v("NearbyTouched", o.NearbyTouched);
    v("TrafficGrid", o.TrafficGrid);
    v("Traffic", o.Traffic);
    v("trafficAt", o.trafficAt);
    v("Taps", o.Taps);
    v("trafficSeen", o.trafficSeen);
    v("trafficNow", o.trafficNow);
    v("Food", o.Food);
    v("seed", o.seed);
}
template <typename V> static void Walk(ColonyClock& o, V& v)
{
    v("day", o.day);
    v("dayStep", o.dayStep);
    v("timeLapse", o.timeLapse);
    v("book", o.book);
}
template <typename V> static void Walk(AntBio& o, V& v)
{
    v("alive", o.alive);
    v("goal", o.goal);
    v("visits", o.visits);
    v("ageDays", o.ageDays);
    v("fat", o.fat);
    v("water", o.water);
    v("excite", o.excite);
    v("spores", o.spores);
    v("desiredVolume", o.desiredVolume);
    v("strain", o.strain);
    v("trips", o.trips);
    v("home", o.home);
}
template <typename V> static void Walk(HabitatItem& o, V& v)
{
    v("kind", o.kind);
    v("pos", o.pos);
    v("half", o.half);
    v("amount", o.amount);
    v("endless", o.endless);
    v("capacity", o.capacity);
    v("molar", o.molar);
    v("reach", o.reach);
    v("inner", o.inner);
}
template <typename V> static void Walk(Aphid& o, V& v)
{
    v("cell", o.cell);
    v("normal", o.normal);
    v("ang", o.ang);
    v("h", o.h);
    v("va", o.va);
    v("vh", o.vh);
    v("goalAng", o.goalAng);
    v("goalH", o.goalH);
    v("walk", o.walk);
    v("turn", o.turn);
    v("drop", o.drop);
    v("ageDays", o.ageDays);
    v("tapped", o.tapped);
    v("alive", o.alive);
}
template <typename V> static void Walk(Prey& o, V& v)
{
    v("pos", o.pos);
    v("vel", o.vel);
    v("yaw", o.yaw);
    v("goalYaw", o.goalYaw);
    v("timer", o.timer);
    v("life", o.life);
    v("loose", o.loose);
    v("away", o.away);
    v("grip", o.grip);
    v("holders", o.holders);
    v("state", o.state);
    v("cell", o.cell);
    v("kind", o.kind);
    v("mg", o.mg);
    v("full", o.full);
    v("ageDays", o.ageDays);
    v("refill", o.refill);
    v("placed", o.placed);
}
template <typename V> static void Walk(Beetle& o, V& v)
{
    v("state", o.state);
    v("pos", o.pos);
    v("fwd", o.fwd);
    v("up", o.up);
    v("ang", o.ang);
    v("h", o.h);
    v("turn", o.turn);
    v("time", o.time);
    v("stay", o.stay);
    v("bout", o.bout);
    v("contact", o.contact);
    v("calm", o.calm);
    v("search", o.search);
    v("eatTime", o.eatTime);
    v("eaten", o.eaten);
    v("wings", o.wings);
    v("pause", o.pause);
    v("wobble", o.wobble);
    v("prey", o.prey);
    v("attackers", o.attackers);
    v("from", o.from);
    v("to", o.to);
    v("v0", o.v0);
    v("v1", o.v1);
    v("flight", o.flight);
}
template <typename V> static void Walk(DecoItem& o, V& v)
{
    v("shape", o.shape);
    v("cell", o.cell);
    v("radius", o.radius);
    v("slope", o.slope);
}
template <typename V> static void Walk(DecoBody& o, V& v)
{
    v("center", o.center);
    v("slope", o.slope);
}
template <typename V> static void Walk(StreamPoint& o, V& v)
{
    v("pos", o.pos);
    v("half", o.half);
    v("depth", o.depth);
    v("way", o.way);
}
template <typename V> static void Walk(Swimmer& o, V& v)
{
    v("ant", o.ant);
    v("pos", o.pos);
    v("time", o.time);
    v("rest", o.rest);
    v("ashore", o.ashore);
}
template <typename V> static void Walk(Habitat& o, V& v)
{
    v("On", o.On);
    v("Grid", o.Grid);
    v("Items", o.Items);
    v("Aphids", o.Aphids);
    v("PreyItems", o.PreyItems);
    v("Ladybird", o.Ladybird);
    v("PreyWanted", o.PreyWanted);
    v("Deco", o.Deco);
    v("DecoBodies", o.DecoBodies);
    v("Liquid", o.Liquid);
    v("Stream", o.Stream);
    v("StreamEdge", o.StreamEdge);
    v("Swimmers", o.Swimmers);
    v("Heat", o.Heat);
    v("HeatSize", o.HeatSize);
    v("HeatGround", o.HeatGround);
    v("Stats", o.Stats);
    v("Nest", o.Nest);
    v("DayClock", o.DayClock);
    v("Vibration", o.Vibration);
    v("Stress", o.Stress);
    v("Care", o.Care);
    v("SeasonDrop", o.SeasonDrop);
    v("WinterLeft", o.WinterLeft);
    v("MatPower", o.MatPower);
    v("LampPower", o.LampPower);
    v("LightMode", o.LightMode);
    v("beyondSugar", o.beyondSugar);
    v("WasteRequests", o.WasteRequests);
    v("winterStop", o.winterStop);
    v("rng", o.rng);
    v("heatDebt", o.heatDebt);
    v("births", o.births);
    v("losses", o.losses);
    v("endless", o.endless);
    v("heatTarget", o.heatTarget);
    v("roomDay", o.roomDay);
    v("treatLeft", o.treatLeft);
    v("treatIn", o.treatIn);
    v("swimRng", o.swimRng);
    v("matX", o.matX);
    v("beetleRng", o.beetleRng);
    v("beetleGap", o.beetleGap);
}
template <typename V> static void Walk(ForagerMind& o, V& v)
{
    v("guide", o.guide);
    v("lay", o.lay);
    v("drank", o.drank);
    v("visited", o.visited);
    v("layNext", o.layNext);
    v("altGoal", o.altGoal);
    v("altVisits", o.altVisits);
    v("altMem", o.altMem);
    v("satisfied", o.satisfied);
    v("recruited", o.recruited);
    v("out", o.out);
    v("first", o.first);
    v("ev", o.ev);
    v("want", o.want);
    v("noProtein", o.noProtein);
    v("onTrail", o.onTrail);
    v("lost", o.lost);
    v("pushed", o.pushed);
    v("spurned", o.spurned);
    v("expects", o.expects);
    v("knowsWater", o.knowsWater);
    v("milker", o.milker);
    v("source", o.source);
    v("commit", o.commit);
    v("forkCool", o.forkCool);
    v("dir", o.dir);
    v("pull", o.pull);
    v("desire", o.desire);
    v("bout", o.bout);
    v("encounters", o.encounters);
    v("hungerSeen", o.hungerSeen);
    v("proteinSeen", o.proteinSeen);
    v("lean", o.lean);
    v("excite", o.excite);
    v("hunt", o.hunt);
    v("linger", o.linger);
    v("called", o.called);
    v("vain", o.vain);
    v("heat", o.heat);
    v("aim", o.aim);
    v("stuck", o.stuck);
    v("detours", o.detours);
    v("beyond", o.beyond);
    v("around", o.around);
    v("closest", o.closest);
    v("last", o.last);
    v("block", o.block);
}
template <typename V> static void Walk(ForageSource& o, V& v)
{
    v("pos", o.pos);
    v("radius", o.radius);
    v("amount", o.amount);
    v("molar", o.molar);
    v("item", o.item);
    v("plant", o.plant);
    v("big", o.big);
    v("treat", o.treat);
    v("kind", o.kind);
    v("drinkers", o.drinkers);
}
template <typename V> static void Walk(Foraging::CellProtein& o, V& v)
{
    v("larvaNeed", o.larvaNeed);
    v("queenNeed", o.queenNeed);
    v("told", o.told);
    v("carried", o.carried);
    v("larvae", o.larvae);
    v("ants", o.ants);
    v("lean", o.lean);
}
template <typename V> static void Walk(Foraging& o, V& v)
{
    v("Minds", o.Minds);
    v("Smell", o.Smell);
    v("Home", o.Home);
    v("Sources", o.Sources);
    v("Stats", o.Stats);
    v("ExitTrail", o.ExitTrail);
    v("BroodDry", o.BroodDry);
    v("ProteinNeed", o.ProteinNeed);
    v("smellFast", o.smellFast);
    v("smellSlow", o.smellSlow);
    v("rawFast", o.rawFast);
    v("rawSlow", o.rawSlow);
    v("cellHunger", o.cellHunger);
    v("cellCount", o.cellCount);
    v("blockCount", o.blockCount);
    v("cellProtein", o.cellProtein);
    v("blocksX", o.blocksX);
}
template <typename V> static void Walk(SeasonClock& o, V& v)
{
    v("waveDay", o.waveDay);
    v("strength", o.strength);
    v("coldSum", o.coldSum);
    v("warmSum", o.warmSum);
    v("meanTemp", o.meanTemp);
    v("queenAge", o.queenAge);
    v("reserve", o.reserve);
    v("eggDebt", o.eggDebt);
    v("orphan", o.orphan);
    v("careless", o.careless);
    v("lackDays", o.lackDays);
    v("queenDead", o.queenDead);
    v("founding", o.founding);
    v("waveCount", o.waveCount);
    v("cooled", o.cooled);
}
template <typename V> static void Walk(BroodBio& o, V& v)
{
    v("progress", o.progress);
    v("caste", o.caste);
    v("dormant", o.dormant);
    v("wintered", o.wintered);
    v("fed", o.fed);
}
template <typename V> static void Walk(Sexual& o, V& v)
{
    v("cell", o.cell);
    v("prev", o.prev);
    v("state", o.state);
    v("caste", o.caste);
    v("ageDays", o.ageDays);
    v("timer", o.timer);
    v("rival", o.rival);
}
template <typename V> static void Walk(Rivals::Queen& o, V& v)
{
    v("alive", o.alive);
    v("fertility", o.fertility);
    v("reserve", o.reserve);
    v("eggDebt", o.eggDebt);
}
template <typename V> static void Walk(Rivals& o, V& v)
{
    v("Q", o.Q);
}
template <typename V> static void Walk(Daughter& o, V& v)
{
    v("seed", o.seed);
    v("fertility", o.fertility);
    v("flightDay", o.flightDay);
}
template <typename V> static void Walk(ColonyYear& o, V& v)
{
    v("On", o.On);
    v("Clock", o.Clock);
    v("Brood", o.Brood);
    v("Sexuals", o.Sexuals);
    v("Doomed", o.Doomed);
    v("DyingDays", o.DyingDays);
    v("DyingCause", o.DyingCause);
    v("DistStrewn", o.DistStrewn);
    v("Torpid", o.Torpid);
    v("YearDay0", o.YearDay0);
    v("TempOffset", o.TempOffset);
    v("Hibernating", o.Hibernating);
    v("Foragers", o.Foragers);
    v("ForagersLost", o.ForagersLost);
    v("AteSugar", o.AteSugar);
    v("SeenSugar", o.SeenSugar);
    v("DietNow", o.DietNow);
    v("DietRatio", o.DietRatio);
    v("Fertility", o.Fertility);
    v("Others", o.Others);
    v("Wind", o.Wind);
    v("EggsLaid", o.EggsLaid);
    v("EggsEaten", o.EggsEaten);
    v("LarvaeEaten", o.LarvaeEaten);
    v("FlownGynes", o.FlownGynes);
    v("FlownMales", o.FlownMales);
    v("Skipped", o.Skipped);
    v("NestDug", o.NestDug);
    v("NestPlaced", o.NestPlaced);
    v("DeadAge", o.DeadAge);
    v("DeadHunger", o.DeadHunger);
    v("DeadThirst", o.DeadThirst);
    v("DeadClimate", o.DeadClimate);
    v("Daughters", o.Daughters);
    v("held", o.held);
    v("strewnQueue", o.strewnQueue);
    v("tendPause", o.tendPause);
    v("strewnWait", o.strewnWait);
    v("careGap", o.careGap);
    v("settleMoves", o.settleMoves);
    v("settleUntil", o.settleUntil);
    v("rng", o.rng);
    v("ripeWait", o.ripeWait);
}
template <typename V> static void Walk(WasteItem& o, V& v)
{
    v("cell", o.cell);
    v("kind", o.kind);
    v("onMidden", o.onMidden);
    v("ageDays", o.ageDays);
    v("size", o.size);
    v("mold", o.mold);
    v("wetDays", o.wetDays);
    v("carrier", o.carrier);
}
template <typename V> static void Walk(Toilet& o, V& v)
{
    v("cell", o.cell);
    v("uses", o.uses);
    v("walls", o.walls);
    v("foundDay", o.foundDay);
    v("crowded", o.crowded);
}
template <typename V> static void Walk(AntGrid& o, V& v)
{
    v("grid", o.grid);
    v("start", o.start);
    v("items", o.items);
    v("fill", o.fill);
}
template <typename V> static void Walk(Hygiene& o, V& v)
{
    v("Waste", o.Waste);
    v("Toilets", o.Toilets);
    v("Spots", o.Spots);
    v("BroodSpores", o.BroodSpores);
    v("Gut", o.Gut);
    v("DistToilet", o.DistToilet);
    v("Sick", o.Sick);
    v("Stats", o.Stats);
    v("Pile", o.Pile);
    v("nearby", o.nearby);
    v("meetBest", o.meetBest);
    v("toiletQueue", o.toiletQueue);
    v("reachQueue", o.reachQueue);
    v("reach", o.reach);
    v("prevMode", o.prevMode);
    v("prevRole", o.prevRole);
    v("prevStage", o.prevStage);
    v("prevPartner", o.prevPartner);
    v("prevCrop", o.prevCrop);
    v("lingered", o.lingered);
    v("groomFor", o.groomFor);
    v("prevFeeds", o.prevFeeds);
    v("wasteRequests", o.wasteRequests);
    v("rng", o.rng);
}
template <typename V> static void Walk(Intruder& o, V& v)
{
    v("body", o.body);
    v("walk", o.walk);
    v("state", o.state);
    v("colony", o.colony);
    v("attackers", o.attackers);
    v("harm", o.harm);
    v("time", o.time);
}
template <typename V> static void Walk(Alarm& o, V& v)
{
    v("Scent", o.Scent);
    v("Acid", o.Acid);
    v("Intruders", o.Intruders);
    v("Harm", o.Harm);
    v("Shake", o.Shake);
    v("DistSafe", o.DistSafe);
    v("Stats", o.Stats);
    v("nearby", o.nearby);
    v("safeQueue", o.safeQueue);
    v("shakeWait", o.shakeWait);
    v("shaking", o.shaking);
    v("adapt", o.adapt);
    v("lo", o.lo);
    v("hi", o.hi);
    v("scentOn", o.scentOn);
    v("safe", o.safe);
    v("disturbLeft", o.disturbLeft);
    v("evacLeft", o.evacLeft);
    v("guardNeed", o.guardNeed);
    v("shook", o.shook);
    v("returnTime", o.returnTime);
    v("lamp", o.lamp);
    v("lampMode", o.lampMode);
    v("camp", o.camp);
    v("returning", o.returning);
    v("rng", o.rng);
}
template <typename V> static void Walk(SimWorld& o, V& v)
{
    v("Soil", o.Soil);
    v("Ants", o.Ants);
    v("Motion", o.Motion);
    v("Clock", o.Clock);
    v("Bio", o.Bio);
    v("Habitat", o.Habitat);
    v("Foraging", o.Foraging);
    v("Year", o.Year);
    v("Hygiene", o.Hygiene);
    v("Alarm", o.Alarm);
    v("Seed", o.Seed);
    v("Tick", o.Tick);
    v("Initialized", o.Initialized);
    v("SettledDay", o.SettledDay);
}
