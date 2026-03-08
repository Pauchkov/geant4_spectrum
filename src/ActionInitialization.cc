#include "ActionInitialization.hh"
#include "PrimaryGeneratorAction.hh"
#include "EventAction.hh"
#include "SteppingAction.hh"
#include "RunAction.hh"

void ActionInitialization::BuildForMaster() const
{
    SetUserAction(new RunAction());
}

void ActionInitialization::Build() const
{
    auto runAction = new RunAction();
    SetUserAction(runAction);

    auto gen = new PrimaryGeneratorAction();
    SetUserAction(gen);

    auto eventAction = new EventAction(runAction);
    SetUserAction(eventAction);

    auto stepAction = new SteppingAction(eventAction, runAction);
    SetUserAction(stepAction);
}
