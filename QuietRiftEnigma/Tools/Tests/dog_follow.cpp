#include "../../Source/QuietRiftEnigma/Public/Wildlife/QRDogFollow.h"
#include <cassert>

int main()
{
	FQRDogFollow D;
	D.Update(360,0,0);
	assert(!D.Moving);
	D.Update(460,0,1);
	assert(D.Moving && !D.Running);
	D.Update(360,215,2);
	assert(D.Moving);
	D.Update(780,220,3);
	assert(D.Running);
	D.Update(600,650,4);
	assert(D.Running);
	D.Update(420,600,5);
	assert(D.Moving && !D.Running);
	D.Update(275,215,6);
	assert(!D.Moving);
	D.Update(420,0,7);
	assert(!D.Moving);
	D.Update(3600,0,8);
	assert(!D.NeedsRecovery(3600,17.99));
	D.Update(3600,300,18);
	assert(!D.NeedsRecovery(3600,18));
	D.Update(3600,0,20);
	assert(D.NeedsRecovery(3600,30));
	D.Update(3400,0,31);
	assert(!D.NeedsRecovery(3400,60));
	assert(D.NeedsRecovery(9500,61));
	// Warning: a moving hunter at 30 m, a lurking one only at 16 m, raiders at 45 m.
	using namespace QRDogWarn;
	assert(Smells(3000,true,false) && !Smells(3000,false,false));
	assert(Smells(1500,false,false) && !Smells(3600,true,false));
	assert(Smells(4400,false,true) && !Smells(4600,true,true));
	assert(ShouldWarn(false,5,4) && !ShouldWarn(true,5,4) && ShouldWarn(true,20,4));
	// Facing +X: +Y is right, -X behind, -Y left.
	assert(Side(1,0,10,1)==0 && Side(1,0,1,10)==1 && Side(1,0,-10,1)==2 && Side(1,0,1,-10)==3);
	// Facing +Y: -X is right.
	assert(Side(0,1,-10,0)==1 && Side(0,1,10,0)==3 && Side(0,1,0,10)==0);

	// Whom it fights. A hunter 15 m from its person: yes. At 25 m: no.
	namespace F = QRDogFight;
	F::FFoe Hunter; Hunter.FromGround=1500; Hunter.FromDog=1200; Hunter.MassKg=90;
	assert(F::Rank(Hunter)>0);
	F::FFoe Off=Hunter; Off.FromGround=2500;
	assert(F::Rank(Off)==0);
	// One that hurt its person is followed further, but never past the leash.
	Off.bHurtPerson=true;
	assert(F::Rank(Off)>0);
	Off.FromGround=3300;
	assert(F::Rank(Off)==0);
	// An Ironstag (600 kg) only once it hurt its person; a Pillarback never.
	F::FFoe Big=Hunter; Big.MassKg=600;
	assert(F::Rank(Big)==0);
	Big.bHurtPerson=true;
	assert(F::Rank(Big)>0);
	Big.MassKg=2400;
	assert(F::Rank(Big)==0);
	// Who comes first: the one that hurt its person, a raider, the one that
	// bit the dog, any other. Within one kind the nearest.
	F::FFoe Raider=Hunter; Raider.bRaider=true; Raider.FromDog=1900;
	F::FFoe Biter=Hunter; Biter.bHurtDog=true; Biter.FromDog=1900;
	F::FFoe Worst=Hunter; Worst.bHurtPerson=true; Worst.FromDog=3100;
	F::FFoe Close=Hunter; Close.FromDog=100;
	assert(F::Rank(Worst)>F::Rank(Raider) && F::Rank(Raider)>F::Rank(Biter) && F::Rank(Biter)>F::Rank(Close) && F::Rank(Close)>F::Rank(Hunter));
	// Held on to: another hunter that is nearer doesn't distract it, one that
	// hurts its person does, however far away the dog is.
	assert(F::Rank(Close)<F::Rank(Hunter)+F::HoldOn);
	Worst.FromDog=20000;
	assert(F::Rank(Worst)>F::Rank(Raider)+F::HoldOn);
	// Falls back below 35 % and stays back until 55 %.
	assert(!F::FallsBack(false,.40) && F::FallsBack(false,.30) && F::FallsBack(true,.50) && !F::FallsBack(true,.60));
	assert(F::FallsBack(false,F::UpAgainAt));   // on its feet again is not fit to fight
	// Lets go: past the leash, nine seconds without a bite, or it runs.
	assert(!F::LetsGo(1000,2,false,300) && F::LetsGo(3300,0,false,300) && F::LetsGo(1000,9.5,false,300));
	assert(F::LetsGo(1000,1,true,700) && !F::LetsGo(1000,1,true,300));
	assert(F::IsTreat("FOD_RAW_MEAT") && F::IsTreat("FOD_COOKED_MEAT") && F::IsTreat("FOD_JERKY_STRIP") && F::IsTreat("FOD_DRAY_MEAT_LARGE"));
	assert(!F::IsTreat("MAT_BULK_MEAT_SACK") && !F::IsTreat("FOD_LATTICE_TUBER") && !F::IsTreat("MED_BANDAGE"));
	// Every world has a name for it, and not all the same one.
	int Same=0;
	for (unsigned Seed=0; Seed<100; ++Seed)
	{
		assert(F::NameFor(Seed) && F::NameFor(Seed)[0]);
		Same+=F::NameFor(Seed)==F::NameFor(1337);
	}
	assert(Same<40);

	// One it could not reach: a breather first, then left alone while it stands
	// behind its wall, but not once it has come out, and not for ever.
	assert(QRDogFight::Shuns(0,0) && QRDogFight::Shuns(QRDogFight::ShunSeconds-1,2000));
	assert(!QRDogFight::Shuns(QRDogFight::ShunSeconds,QRDogFight::ShunMovedCm));
	assert(QRDogFight::Shuns(QRDogFight::ShunSeconds+30,100));
	assert(!QRDogFight::Shuns(QRDogFight::ShunLongest,0));
}
