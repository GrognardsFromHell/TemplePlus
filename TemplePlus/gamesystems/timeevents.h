#pragma once

#include "gametime.h"
#include "gamesystem.h"
#include "frozen_obj_ref.h"

struct GameSystemConf;

#pragma pack(push, 1)

/*
	There are three game time clocks that advance under different conditions.
*/
enum class GameClockType : uint32_t {
	/*
		Always increased every timestep.
	*/
	RealTime = 0,
	/*
		Only advances while out of combat, [0x10AA83D8] is 0 and the dialog UI is not visible.
		I suspect the 0x10AA83D8 is an end of turn flag
	*/
	GameTime,
	/*
		Advances as long as the dialog UI is not visible, but not while the
		game is otherwise paused.
	*/
	GameTimeAnims,

	ClockTypeCount // number of clock types
};

/*
	The time event system that are available and can handle events.
*/
enum class TimeEventType : uint32_t {
	Debug = 0,
	Anim = 1,
	BkgAnim = 2,
	FidgetAnim = 3,
	Script = 4,
	PythonScript = 5,
	Poison = 6,
	NormalHealing = 7,
	SubdualHealing = 8,
	Aging = 9,
	AI = 10,
	AIDelay = 11,
	Combat = 12,
	TBCombat = 13,
	AmbientLighting = 14,
	WorldMap = 15,
	Sleeping = 16,
	Clock = 17,
	NPCWaitHere = 18,
	MainMenu = 19,
	Light = 20,
	Lock = 21,
	NPCRespawn = 22,
	DecayDeadBodies = 23,
	ItemDecay = 24,
	CombatFocusWipe = 25,
	Fade = 26,
	GFadeControl = 27,
	Teleported = 28,
	SceneryRespawn = 29,
	RandomEncounters = 30,
	ObjFade = 31,
	ActionQueue = 32,
	Search = 33,
	IntgameTurnbased = 34,
	PythonDialog = 35,
	EncumberedComplain = 36,
	PythonRealtime = 37,
	TimeEventSystemCount
};

enum class TimeEventArgType {
	None,
	Int,
	Float,
	Object,
	PythonObject,
	Location
};

/**
 * Contains the specification of how a type of time event is to be handled.
 */
struct TimeEvent;
struct TimeEventTypeSpec {
	GameClockType clock; // Which clock is used for events of this type
	std::function<BOOL(const TimeEvent* event)> expiredCallback; // Called when an event of this type expires
	std::function<BOOL(const TimeEvent* event)> removedCallback; // Called whenever an event is freed (even if not expired)
	bool persistent; // Events of this type are saved to the savegame
	std::array<TimeEventArgType, 4> argTypes; // The types of the arguments stored in the time event

	TimeEventTypeSpec(GameClockType clock,
		std::function<BOOL(const TimeEvent* event)> expiredCallback,
		std::function<BOOL(const TimeEvent* event)> removedCallback,
		bool persistent,
		TimeEventArgType arg1 = TimeEventArgType::None,
		TimeEventArgType arg2 = TimeEventArgType::None,
		TimeEventArgType arg3 = TimeEventArgType::None,
		TimeEventArgType arg4 = TimeEventArgType::None
		) : clock(clock), expiredCallback(expiredCallback), removedCallback(removedCallback), persistent(persistent), argTypes({arg1, arg2, arg3, arg4}) {
	}
};

// Get the argument types for a specific type of time event
const TimeEventTypeSpec& GetTimeEventTypeSpec(TimeEventType type);

union TimeEventArg {
	int32_t int32;
	float float32;
	objHndl handle;
	PyObject *pyobj;
	LocAndOffsets location;
};

struct TimeEvent {
	GameTime time;
	TimeEventType system;
	int padding = 0;
	TimeEventArg params[4];
};

struct TimeEventListEntry {
	TimeEvent evt;
	// Keeps track of objs referenced in the time event
	FrozenObjRef objects[4];
	// Linked list ptr to next entry
	TimeEventListEntry* nextEvent;

	bool ObjHandlesValid();
	bool IsValid(int isLoadingMap); // can do object handle recovery
};

#pragma pack(pop)

class TimeEventSystem : public GameSystem, public SaveGameAwareGameSystem, public ResetAwareGameSystem, public TimeAwareGameSystem {
friend class TimeEventHooks;
public:
	static constexpr auto Name = "TimeEvent";
	TimeEventSystem(const GameSystemConf &config);
	~TimeEventSystem();
	void Reset() override;
	bool SaveGame(TioFile *file) override;
	bool LoadGame(GameSystemSaveFile* saveFile) override;
	void AdvanceTime(uint32_t time) override;
	const std::string &GetName() const override;
	void MapScriptTick(); // python map_tick.on_tick(mapId, elapsedMs), anim clock

	void LoadForCurrentMap();
	void ClearForMapClose();

	BOOL Schedule(TimeEvent &evt, uint32_t delayInMs, GameTime *triggerTimeOut = nullptr);

	BOOL ScheduleAbsolute(TimeEvent &evt, const GameTime &baseTime, uint32_t delayInMs, GameTime *triggerTimeOut = nullptr);

	/**
	 * Schedule an event for immediate execution the next time the simulation is run.
	 */
	BOOL ScheduleNow(TimeEvent &evt);

	GameTime GetTime();
	GameTime GetAnimTime();
	GameTime GetRealTime();
	GameTime GetTimeSession(); // like real time but doesn't reset on reload

	bool IsDaytime();

	void GameTimeAdd(const GameTime &advanceBy);

	// It does the same as the previous, but if more than a day is passed
	// additional dispatcher functions are called for the party (DK_NEWDAY_CALENDARICAL)
	void AddTime(int timeInMs);

	string FormatTime(const GameTime &time);

	/**
	 * Removes all time events of the given system type without calling their expiry function.
	 */
	void RemoveAll(TimeEventType type);
	void PushDisableAdvance(); // increases the lock count on time advance

	/**
	 * Removes all time events to which the given predicate applies.
	 */
	using Predicate = std::function<bool(const TimeEvent&)>;
	void Remove(TimeEventType type, Predicate predicate);

private:
	/*
	Adds a timed event to be executed later.
	- evt is the event to add. It is copied. It's time may be adjusted though.
	- delay is the delay from the current time (based on the time event system being used) to the trigger
	- baseTime is optional and allows the current clock to be specified explicitly. This overrides the queue clock.
	- triggerTime is an optional pointer that will be filled with the absolute, calculated trigger time.
	- sourceFile and sourceLine are not used.
	*/
	bool Schedule(TimeEvent *evt, const GameTime *delay, const GameTime *baseTime, GameTime *triggerTimeOut, const char *sourceFile, int sourceLine);
	bool ScheduleInternal(GameTime * time, TimeEvent *evt, GameTime *triggerTimeOut);

	BOOL TimeEventReadFromFile(TioFile * file, TimeEvent * evtOut);

	BOOL TimeEventListEntryAdd(TimeEventListEntry * evt);
	
	BOOL TimeEventParamSerializer(TioFile *file, const TimeEventTypeSpec &sysSpec, TimeEventListEntry *listNode);
	
	bool IsInAdvanceTime();

	GameTime mSessionTime;
private:
	// Container lid animation while looting (see AdvanceTime): the looted container's Anim events run on
	// their own clock while the loot window keeps the anim clock stopped for everything else.
	bool mLootAnimActive = false;
	objHndl mLootAnimObj = objHndl::null;
	GameTime mLootAnimStart;
	GameTime mLootAnimTime;
	objHndl LootedContainer();
	void LootAnimEnd(GameTime &animTime);
	void LootAnimExpire(GameTime &animTime);

	uint32_t mapTickAccumMs = 0;
	uint32_t mapTickIntervalMs = 1000;
	bool mapTickEnabled = true;
	PyObject *mapTickFunc = nullptr;
};
