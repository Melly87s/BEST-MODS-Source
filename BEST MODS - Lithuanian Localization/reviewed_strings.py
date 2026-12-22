"""Player-facing terminology reviewed against the original English game text."""

WEAPON_NAMESPACES = (
    'Dayton.CloseCombatItem.',
    'Dayton.MeleeWeaponItem.',
    'Dayton.RangedWeaponItem.',
    'Dayton.RangedWeaponModItem.',
)

REVIEWED = {
    'Master Bedroom': 'Pagrindinis miegamasis',
    'Provides two beds and a morale bonus.': 'Suteikia dvi lovas ir pakelia nuotaiką.',
    'A really nice bedroom with space for two to sleep comfortably. Boosts morale.':
        'Jaukus miegamasis, kuriame patogiai išsimiega du žmonės. Pakelia nuotaiką.',
    'View Beds': 'Peržiūrėti lovas',
    'BUILT-IN': 'ĮRENGTA',
    'Enact Rationing': 'Riboti maisto davinius',
    'Stretch our food supplies to last longer. Nutrition skills decrease penalties.\r\nWill improve Nutrition skills.':
        'Maisto atsargų užteks ilgiau. Mitybos įgūdžiai sušvelnina neigiamą poveikį.\r\nLavina mitybos įgūdžius.',
    'Close Combat Weapon': 'Artimosios kovos ginklas',
    'POCKETS': 'KIŠENĖS',
    'BACKPACK': 'KUPRINĖ',
    'EQUIPMENT': 'ĮRANGA',
    'SIDEARM': 'ŠONINIS GINKLAS',
    'PRIMARY': 'PAGRINDINIS GINKLAS',
    'RUCKSACK': 'ATSARGŲ KUPRINĖ',
    'SKILLS': 'ĮGŪDŽIAI',
    'TRAITS': 'BRUOŽAI',
    'Traits': 'Bruožai',
    'STANDING': 'STATUSAS',
    'PASSIVES': 'PASYVŪS POVEIKIAI',
    'COST': 'KAINA',
    'Traveling Light': 'Nešamas svoris: mažas',
    'Traveling Heavy': 'Nešamas svoris: didelis',
    'Home Status': 'Bazės būklė',
    'HEARTLAND': 'HEARTLAND',
    'Explore a Deeper Story ': 'Pasinerkite į gilesnę istoriją ',
    'Find Resources/People': 'Ieškoti išteklių ar žmonių',
    'Supply Drops': 'Atsargų pristatymas',
    'Multiplayer': 'Kelių žaidėjų režimas',
    'Recruit Legacy Survivor': 'Pakviesti išsaugotą veikėją',
    "Chef's Kitchen": 'Šefo virtuvė',
    'Kitchen Action Speed': 'Virtuvės veiksmų greitis',
    'Max Stamina': 'Didžiausia ištvermė',
    'Climbing Stamina Cost': 'Ištvermės sąnaudos lipant',
    'Fatigue Severity': 'Nuovargio stiprumas',
    'Max Durability': 'Patvarumas',
    'Quietness': 'Tylumas',
    'Fire Rate': 'Šaudymo greitis',
    'Light Bolt{[0,+]s}': 'Lengvosios arbaleto strėlės',
    'Standard Bolt{[0,+]s}': 'Standartinės arbaleto strėlės',
    'Special Ammo': 'Specialieji šaudmenys',
    'Crossbow Ammo': 'Arbaleto šaudmenys',
    'Crossbow bolts can sometimes be recovered after use.':
        'Iššautas arbaleto strėles kartais galima susigrąžinti.',
    "Some crossbows use this lightweight ammunition. It's smaller than a standard crossbow bolt, "
    'but still fully capable of scoring a silent head shot.<br><br>Light bolts can often be recovered after use.':
        'Šias lengvas strėles naudoja kai kurie arbaletai. Jos mažesnės už standartines, tačiau jomis '
        'vis tiek galima tyliai pataikyti į galvą.<br><br>Iššautas lengvąsias strėles dažnai galima susigrąžinti.',
    'Most crossbows use this deadly projectile, which makes no noise as it takes out its target.'
    '<br><br>Standard bolts can often be recovered after use.':
        'Šias strėles naudoja dauguma arbaletų. Jomis galima tyliai pašalinti taikinį.'
        '<br><br>Iššautas standartines strėles dažnai galima susigrąžinti.',
    'Need books to learn new skills? Look them up in libraries or offices.':
        'Reikia knygų naujiems įgūdžiams įgyti? Ieškokite jų bibliotekose arba biuruose.',
    'View Details': 'Rodyti informaciją',
    'Open Closet': 'Atidaryti drabužių spintą',
    'Take Control': 'Žaisti už šį veikėją',
    'Enlist Follower': 'Pasiimti kartu',
    'Enlist Follower (HOLD)': 'Pasiimti kartu (palaikyti)',
    'Dismiss Follower': 'Palydovą išsiųsti namo',
    ' (Follower)': ' (palydovas)',
    'Choose a Leader': 'Išrinkti vadą',
    'Demote Leader': 'Nušalinti vadą',
    'Cancel Demotion': 'Atšaukti vado nušalinimą',
    'Demote this Leader?': 'Nušalinti šį vadą?',
    'Cancel Leader Demotion?': 'Atšaukti vado nušalinimą?',
    'The leader cannot be demoted right now.': 'Šiuo metu vado nušalinti negalima.',
    'Your current survivor cannot be marked for demotion.': 'Pirmiausia pasirink valdyti kitą veikėją.',
    'Dead or exiled survivors cannot be marked for demotion. ':
        'Mirusio ar išvaryto veikėjo pažymėti nušalinimui negalima. ',
    'You will still need to approach them in person to deliver the bad news.':
        'Kad tai patvirtintum, prieik prie veikėjo ir pasikalbėk.',
    'Exile': 'Išvaryti',
    'Exile Survivor': 'Išvaryti iš bendruomenės',
    'Exile (HOLD)': 'Išvaryti (palaikyti)',
    'Cancel Exile': 'Atšaukti išvarymą',
    'EXILE SURVIVOR?': 'IŠVARYTI IŠ BENDRUOMENĖS?',
    'Mark this Survivor for Exile?': 'Pažymėti veikėją išvaryti iš bendruomenės?',
    'Unmark this Survivor for Exile?': 'Atšaukti veikėjo išvarymą?',
    'Are you sure you want to kick this survivor out of your community?':
        'Ar tikrai nori išvaryti šį veikėją iš bendruomenės?',
    'Exiling a survivor is permanent! ': 'Išvaryto veikėjo susigrąžinti nebegalėsi. ',
    'Exiling a survivor is permanent, and will abandon {ExclusiveMissionText}':
        'Išvaryto veikėjo susigrąžinti nebegalėsi. Taip pat bus nutraukta misija „{ExclusiveMissionText}“.',
    'Dead or exiled survivor cannot be marked for exile. ':
        'Šis veikėjas jau miręs arba išvarytas. ',
    'This survivor cannot be exiled right now.': 'Šiuo metu šio veikėjo išvaryti negalima.',
    'Your current survivor cannot be marked for exile.': 'Pirmiausia pasirink valdyti kitą veikėją.',
    'Send To Legacy Pool': 'Išsaugoti ateičiai',
    'Send To Legacy Pool (HOLD)': 'Išsaugoti ateičiai (palaikyti)',
    'Cancel Sending to Legacy Pool': 'Atšaukti išsaugojimą',
    'Legacy Pool': 'Išsaugoti veikėjai',
    'Legacy Survivor Pool ({CurrentSurvivorCount}/{MaxSurvivorCount})':
        'Išsaugoti veikėjai ({CurrentSurvivorCount}/{MaxSurvivorCount})',
    'Move to Pool': 'Išsaugoti ateičiai',
    'Remove From Legacy (HOLD)': 'Pašalinti iš sąrašo (palaikyti)',
    'Send this Survivor to your legacy pool?': 'Išsaugoti šį veikėją ateičiai?',
    'Mark this Survivor for Sending to your Legacy Pool?': 'Pažymėti veikėją, kurį nori išsaugoti ateičiai?',
    'Cancel Sending this Survivor to Legacy Pool?': 'Atšaukti veikėjo išsaugojimą ateičiai?',
    'You will still need to approach them in person to send them to the legacy pool.':
        'Kad išsaugotum veikėją ateičiai, prieik prie jo ir pasikalbėk.',
    'Your current survivor cannot be marked to send to the legacy pool.':
        'Pirmiausia pasirink valdyti kitą veikėją.',
    'This Survivor cannot be sent to the legacy pool right now': 'Šiuo metu šio veikėjo išsaugoti ateičiai negalima.',
    'Your legacy survivor pool has the maximum amount of survivors.': 'Išsaugotų veikėjų sąrašas pilnas.',
    'All items in their inventory will remain with this survivor until they are recruited into their next community.':
        'Veikėjas paliks bendruomenę su visais savo daiktais. Vėliau galėsi jį su tais pačiais daiktais pakviesti į bendruomenę.',
    'Doing so will abandon {ExclusiveMissionText}.': 'Bus nutraukta misija „{ExclusiveMissionText}“.',
    'Bring a survivor to your community from your legacy survivor pool with any items they may have previously had in their inventory.':
        'Pakviesk išsaugotą veikėją į savo bendruomenę. Jis atsineš visus daiktus, kuriuos turėjo išeidamas.',
    'This survivor will move to your legacy survivor pool.<br>You can retrieve them via the radio or by starting a new community.':
        'Veikėjas bus išsaugotas ateičiai.<br>Jį galėsi pakviesti per radiją arba kurdamas naują bendruomenę.',
    'This survivor will return to your legacy survivor pool.': 'Veikėjas grįš į išsaugotų veikėjų sąrašą.',
    'Your legacy survivor pool is full. Eliminate a survivor to continue.':
        'Išsaugotų veikėjų sąrašas pilnas. Kad galėtum tęsti, pašalink vieną iš jų.',
    'Eliminate {SurvivorName} from your legacy survivor pool?':
        'Pašalinti veikėją {SurvivorName} iš išsaugotų veikėjų sąrašo?',
    'Eliminate a favorite survivor, {SurvivorName}, from your legacy survivor pool?':
        'Pašalinti mėgstamą veikėją {SurvivorName} iš išsaugotų veikėjų sąrašo?',
    'You are about to delete a survivor from your pool.<br>This action is permanent.':
        'Veikėjas bus ištrintas iš sąrašo visam laikui.<br>Jo susigrąžinti nebegalėsi.',
    'Eliminate or add survivors to your legacy survivor pool. Remaining survivors will be deleted along with your save slot. ':
        'Pasirink, kuriuos veikėjus išsaugoti ateičiai. Likę bus ištrinti kartu su šiuo žaidimo įrašu. ',
    'Eliminate or add survivors to your legacy survivor pool. Keeping any survivors continues this community.  ':
        'Pasirink, kuriuos veikėjus išsaugoti ateičiai arba pašalinti. Bendruomenė išliks, jei joje paliksi bent vieną veikėją.  ',
    'Retire {SurvivorName}?': 'Išsaugoti veikėją {SurvivorName} ateičiai?',
    'Recruit {SurvivorName} to your community?': 'Pakviesti veikėją {SurvivorName} į bendruomenę?',
    'Recruit Survivor': 'Pakviesti veikėją',
    'Open Curveball Settings': 'Atidaryti įvykių nustatymus',
    'Toggle Curveball Screen': 'Rodyti arba slėpti įvykių langą',
    'Curveballs': 'Netikėti įvykiai',
    'CURVEBALLS': 'NETIKĖTI ĮVYKIAI',
    'CURVEBALL INTEL': 'APIE ĮVYKĮ',
    'CURVEBALL GOALS': 'ĮVYKIŲ UŽDUOTYS',
    'CURVEBALL SETTINGS': 'ĮVYKIŲ NUSTATYMAI',
    'Curveball Objective': 'Įvykio užduotis',
    'Enable Curveball Events': 'Įjungti netikėtus įvykius',
    'Disable Future Curveball Events': 'Išjungti naujus įvykius',
    'Curveball Settings Screen': 'Įvykių nustatymai',
    'Change Curveball Settings?': 'Keisti įvykių nustatymus?',
    'Toggle Curveball Settings': 'Rodyti arba slėpti įvykių nustatymus',
    'Curveball Customization': 'Įvykių nustatymai',
    'Are you sure you want to change these Curveball Settings?': 'Ar tikrai nori pakeisti įvykių nustatymus?',
    'You have made changes to the Curveball Settings. Would you like to Save Changes, Keep Editing, or Close Without Saving?':
        'Pakeitei įvykių nustatymus. Išsaugoti pakeitimus, redaguoti toliau ar uždaryti neišsaugojus?',
    'There are no active Curveballs': 'Šiuo metu įvykių nėra',
    'There are no ended Curveballs': 'Pasibaigusių įvykių nėra',
    'There are no upcoming Curveballs': 'Numatomų įvykių nėra',
    'There are Curveballs': 'Yra netikėtų įvykių',
    'New Curveball: {Buff.Title}': 'Naujas įvykis: {Buff.Title}',
    'Curveball Event : {CurveballTitle}': 'Netikėtas įvykis: {CurveballTitle}',
    'Clear Curveball: {Buff.Title}': 'Užbaigti įvykį: {Buff.Title}',
    'Curveball Broadcast': 'Pranešimai apie įvykius',
    'You must leave the area before you can clear this Curveball': 'Kad užbaigtum įvykį, pirmiausia palik vietovę.',
    'This Curveball will end over time': 'Šis įvykis po kurio laiko baigsis savaime.',
    'Complete the Objectives to end the Curveball': 'Įvykdyk užduotis, kad įvykis baigtųsi.',
    'Select the list item to view the Upcoming Curveball.': 'Pasirink įvykį sąraše, kad sužinotum, kas laukia.',
    'You will be notified when Curveballs become active.': 'Apie prasidėjusius įvykius gausi pranešimą.',
    'Decide whether you would like to experience more positive or negative Curveballs.':
        'Pasirink, kurių įvykių nori daugiau – naudingų ar žalingų.',
    'Adjust the intensity of Curveballs. Choose to adjust positive and negative effects separately.':
        'Atskirai nustatyk, kokio stiprumo bus naudingi ir žalingi įvykių padariniai.',
    'Adjust the intensity of any negative effects, making negative Curveballs more challenging.':
        'Nustatyk neigiamų padarinių stiprumą. Kuo jie stipresni, tuo sunkiau žaisti.',
    'Adjust the intensity of any positive effects, making positive Curveballs more beneficial.':
        'Nustatyk teigiamų padarinių stiprumą. Kuo jie stipresni, tuo daugiau naudos gausi.',
    'Note: Changes to Balance will not affect existing Curveballs.': 'Pakeitimai galios tik naujiems įvykiams.',
    'Note: Any changes will only happen once any currently Active and Upcoming Curveballs have been completed.':
        'Pakeitimai įsigalios, kai baigsis vykstantys ir jau suplanuoti įvykiai.',
    'Control the time between one Curveball and the next.': 'Pasirink, kiek laiko praeis iki kito įvykio.',
    'Curveballs will soon begin to appear in world. Stay vigilant.': 'Netrukus prasidės netikėti įvykiai. Būk budrus.',
    'CURVEBALLS HAVE AWOKEN': 'PRASIDEDA NETIKĖTI ĮVYKIAI',
    'This will pause future Curveball Events from appearing in the game.': 'Nauji įvykiai kol kas neprasidės.',
    'This will pause future Curveball Events from appearing in your current community.':
        'Tavo dabartinėje bendruomenėje nauji įvykiai kol kas neprasidės.',
    'Any Curveball Events that have started or are currently active will remain in the world until they have expired.':
        'Jau prasidėję įvykiai tęsis iki pabaigos.',
    'Open the Curveballs Menu': 'Atidaryti įvykių meniu',
    'Open the Curveballs Menu.': 'Atidaryk įvykių meniu.',
    'Open the Curveballs Notes': 'Rodyti pastabas apie įvykius',
    'Close the Curveballs Notes': 'Slėpti pastabas apie įvykius',
    'The Curveballs Menu': 'Įvykių meniu',
    'The Curveballs Objectives': 'Įvykių užduotys',
    'You can adjust or turn off Curveballs in the settings on the Curveball page.':
        'Įvykių skiltyje gali pakeisti jų nustatymus arba juos išjungti.',
    'Some Curveballs contain Objectives which are shown on the map and within the Curveball Menu.':
        'Kai kurie įvykiai turi užduočių. Jas rasi žemėlapyje ir įvykių meniu.',
    'Curveballs with Objectives will remain active until the Objective has been completed.':
        'Jei įvykis turi privalomą užduotį, jis baigsis ją įvykdžius.',
    'Certain Curveballs contain Optional Objectives; they are not required to end the Curveball but they help.':
        'Kai kurie įvykiai turi ir papildomų užduočių. Jos padeda, tačiau įvykis gali baigtis ir be jų.',
    'Press {input:UIShoulderButtonLeft} / {input:UIShoulderButtonRight} to tab over to the Curveballs Menu.':
        'Paspausk {input:UIShoulderButtonLeft} / {input:UIShoulderButtonRight} ir pereik į įvykių meniu.',
    '{input:UIShoulderButtonLeft},{input:UIShoulderButtonRight} Tab to the Curveballs Menu.':
        '{input:UIShoulderButtonLeft},{input:UIShoulderButtonRight} Pereik į įvykių meniu.',
    '{input:opencyclemenu} Open the Curveballs Menu.': '{input:opencyclemenu} Atidaryk įvykių meniu.',
    '{input:OpenJournalUI} Open the Curveballs Menu.': '{input:OpenJournalUI} Atidaryk įvykių meniu.',
    '{input:OpenJournalUI} Open the Curveballs Menu': '{input:OpenJournalUI} Atidaryti įvykių meniu',
    '{input:opencyclemenu} Return to the Curveballs Menu.': '{input:opencyclemenu} Grįžk į įvykių meniu.',
    '{input:openjournalui} Return to the Curveballs Menu.': '{input:openjournalui} Grįžk į įvykių meniu.',
    'Curveballs with specific Locations are shown on the Map. Press {input:openmapui} to view your Map.':
        'Žemėlapyje pažymėti įvykiai, turintys konkrečią vietą. Žemėlapį atidaryk paspaudęs {input:openmapui}.',
    'ACTIVE EFFECTS:': 'KAS PASIKEITĖ:',
    'Bait Crate': 'Palikta maisto dėžė',
    'Supply Drop Luring Zombies': 'Maisto dėžė traukia zombius',
    "A supply drop was called in but no one turned up to collect it. The crate itself contains something that's luring the zombies.":
        'Kažkas iškvietė atsargų siuntą, bet dėžės niekas nepasiėmė. Kažkas jos viduje traukia zombius.',
    'The food supply crate has been sitting there for a while. The aroma has started to attract zombies in the area to its location.':
        'Dėžė čia stovi jau kurį laiką. Maisto kvapas traukia aplinkinius zombius.',
    'Supply Crate is Luring Zombies': 'Dėžė traukia zombius',
    'An emergency food supply crate was called into the area but no one came to collect it. The supply crate should contain a good amount of food and supplies.':
        'Čia buvo pristatyta skubi maisto siunta, bet jos niekas nepasiėmė. Dėžėje turėtų būti nemažai maisto ir kitų atsargų.',
    'Supply Crate Full of Food Found': 'Rasta dėžė, pilna maisto',
    'I found a precise location on that crate in {LureCrate_RegionLocation.name}. Sending over the location.':
        'Radau tikslią dėžės vietą ({LureCrate_RegionLocation.name}). Persiunčiu koordinates.',
    "We've received the location of the supply crate. Let's go grab it!":
        'Gavome dėžės koordinates. Važiuojam jos pasiimti!',
    "There's an abandoned supply crate somewhere at {LureCrate_RegionLocation.name}...":
        'Kažkur šioje vietovėje palikta atsargų dėžė ({LureCrate_RegionLocation.name})…',
    "Sounds like another survivor couldn't make it there safely. When I can, I'll ping the location over to you again.":
        'Panašu, kad kitas žmogus ten saugiai nenusigavo. Kai tik galėsiu, dar kartą pažymėsiu vietą tavo žemėlapyje.',
    "Whoever called it in didn't get over to it in one piece. I'll ping the location when I can.":
        'Kas užsakė tą siuntą, pats iki jos nenusigavo sveikas. Kai galėsiu, pažymėsiu vietą žemėlapyje.',
    'We could always use more food. Thanks for the info!': 'Daugiau maisto tikrai pravers. Ačiū, kad pranešei!',
    'We have collected the crate as requested and dispersed the zombies.':
        'Dėžę pasiėmėme, o zombius išvaikėme.',
    'Gargantua Mutation': 'Mutavę zombiai milžinai',
    'More Ferocious {Effect.ZombieTypeAlternate}': '{Effect.ZombieTypeAlternate} tapo nuožmesni',
    '{Effect.ZombieTypeAlternate} have obtained a Gargantua mutation. They are tougher, stronger and overall more dangerous!':
        '{Effect.ZombieTypeAlternate} mutavo. Dabar jie stipresni, atsparesni ir pavojingesni.',
    'Kill a Gargantua Juggernaut': 'Nukauk mutavusį zombį milžiną',
    'Kill a Juggernaut affected by the Gargantua mutation.': 'Nukauk zombį milžiną, kurį sustiprino ši mutacija.',
    'The Juggernaut is more resilient to melee attacks.': 'Zombiui milžinui smūgiai iš arti daro mažiau žalos.',
    'Juggernaut Melee Resistance': 'Zombis milžinas atsparesnis smūgiams',
    'Hopefully that sends a message to the other mutated Juggs in the area...':
        'Tikėkimės, kiti mutavę zombiai milžinai supras užuominą…',
    'Some other enclave said they managed to kill one of those mutated Juggernauts, and it stopped any more from showing up...':
        'Kita grupė pasakojo, kad nukovė vieną mutavusį zombį milžiną ir daugiau jų ten nebepasirodė…',
    "Pheromones or something, they said. Not sure I understand, but it's worth a try!":
        'Minėjo kažkokius feromonus. Nelabai suprantu, bet verta pabandyti!',
    'We heard over the radio that an entire enclave got wiped out by a Juggernaut...':
        'Per radiją girdėjom, kad vienas zombis milžinas išžudė visą grupę…',
    'Juggernauts have been acting strange again. I reckon we are going to see the Gargantua mutation come back.':
        'Zombiai milžinai vėl keistai elgiasi. Panašu, kad grįžta ta mutacija.',
    'We need to be extra careful out there if the deadlier Juggernauts are coming back.':
        'Jei grįžta pavojingesni zombiai milžinai, lauke reikės ypač saugotis.',
    "This one was different: it was stronger, tougher and they couldn't bring it down! It's only a matter of time before one comes this way.":
        'Šitas buvo kitoks. Stipresnis, atsparesnis, ir jie jo neįveikė! Anksčiau ar vėliau toks užklys ir čia.',
    'If Juggernauts are mutating to be more deadly, we need to watch our backs out there.':
        'Jei zombiai milžinai mutuoja ir darosi pavojingesni, lauke turim būti atsargesni.',
    'We have managed to drive out the Juggernauts with the Gargantua Mutation, but their return is a threat.':
        'Mutavusius zombius milžinus išvijome, bet jie dar gali sugrįžti.',
    'Not sure what caused the deadly Juggernaut mutation but it seems to have subsided.':
        'Nežinia, kas mutavo zombius milžinus, bet panašu, kad mutacija atslūgo.',
    'Juggernaut': 'Zombis milžinas',
    'Juggernauts': 'Zombiai milžinai',
    'Juggernaut(s)': 'Zombiai milžinai',
    'Bloater': 'Išsipūtęs zombis',
    'Bloaters': 'Išsipūtę zombiai',
    'Bloater(s)': 'Išsipūtę zombiai',
    'Feral': 'Laukinis zombis',
    'Ferals': 'Laukiniai zombiai',
    'Feral(s)': 'Laukiniai zombiai',
    'Screamer': 'Rėkiantis zombis',
    'Screamers': 'Rėkiantys zombiai',
    'Screamer(s)': 'Rėkiantys zombiai',
    'A Well-Oiled Machine': 'Bazė veikia be trikdžių',
    'Smooth Running Facilities': 'Bazės įranga veikia geriau',
    'Sometimes everything just goes smoothly. The base needs little maintenance and the facilities are more efficient than ever.':
        'Kartais viskas einasi kaip iš pypkės. Bazę reikia rečiau tvarkyti, o jos patalpos ir įranga veikia geriau nei įprastai.',
    'Bangernomics': 'Gendantys automobiliai',
    'Malfunctioning Vehicles': 'Automobiliai sunkiai važiuoja',
    'Brutally Tough Plague Heart': 'Labai atspari maro širdis',
    'Cesspit Zombies': 'Dvokiantys zombiai',
    'Stinky Zombies': 'Nuo zombių sklinda baisi smarvė',
    'Dulled Senses': 'Apsvaigę zombiai',
    'Dazed {Effect.ZombieTypeAlternate}': '{Effect.ZombieTypeAlternate} sunkiai reaguoja į aplinką',
    'Elevated Senses': 'Akylesni zombiai',
    'Highly Perceptive {Effect.ZombieTypeAlternate}': '{Effect.ZombieTypeAlternate} lengviau tave aptinka',
    'Fueling the Plague': 'Maras siurbia degalus',
    'Fuel Being Drained': 'Mažėja degalų atsargos',
    'Finer Things in Life': 'Visi nori prabangos',
    'Luxury Item Popularity Boom': 'Išaugo prabangos prekių paklausa',
    'Luxury items are more sought after than anything else right now. There is a wave of enthusiasm for the finer things in life.':
        'Dabar labiausiai ieškomos prabangos prekės. Žmonės nori save palepinti.',
    'High Temperature Zombies': 'Karščiuojantys zombiai',
    'Infectious {Buff.BloodPlague} {Effect.ZombieTypeAlternate}':
        '{Buff.BloodPlague} {Effect.ZombieTypeAlternate} lengviau užkrečia',
    'High Toxicity Bloaters': 'Nuodingi išsipūtę zombiai',
    'Highly Corrosive Bloaters': 'Jų dujos ypač ėsdinančios',
    'Bloater Gas Kills Nearby Zombies': 'Dujos gali pražudyti aplinkinius zombius',
    'Greater Damage from Bloater Gas': 'Išsipūtusių zombių dujos daro daugiau žalos',
    'Hyper Auditory Mutation': 'Zombiai, kurie geriau girdi',
    '{Effect.ZombieTypeAlternate} with Poor Eyesight, Great Hearing':
        '{Effect.ZombieTypeAlternate} prastai mato, bet puikiai girdi',
    'Influx of Meds': 'Daugiau vaistų',
    'We have found a location on the map which contains a shedload of meds. We should sweep them up before someone else does.':
        'Radome vietą, kur prikrauta vaistų. Pasiimkim juos, kol mūsų neaplenkė.',
    'Juiced Up': 'Sprogstantys zombiai',
    'Fermenting Exploding {Effect.ZombieTypeAlternate}': '{Effect.ZombieTypeAlternate} sprogsta ir aptaško',
    'Just Fed': 'Persiėdę zombiai',
    'Full and Slow {Effect.ZombieTypeAlternate}': '{Effect.ZombieTypeAlternate} prisivalgė ir sulėtėjo',
    'The Lost Platoon': 'Dingęs būrys',
    'Armored Zombies Drop Loot': 'Šarvuoti zombiai palieka grobio',
    'A large group of armored zombies have appeared around a military site. They could be carrying grenades and ammunition.':
        'Prie kariškių objekto pasirodė didelis būrys šarvuotų zombių. Jie gali turėti granatų ir šovinių.',
    'Missing a Few Bolts': 'Bazėje kažkas barška',
    'Noisy Base Activity': 'Bazėje daugiau triukšmo',
    'News Travels': 'Garsas apie mus sklinda',
    'Benefits From a High Reputation': 'Gera reputacija duoda naudos',
    'Out For Blood': 'Ištroškę kraujo',
    'Aggressive {Buff.BloodPlague} {Effect.ZombieTypeAlternate}':
        '{Buff.BloodPlague} {Effect.ZombieTypeAlternate} puola agresyviau',
    'Radio Silence': 'Radijo tyla',
    'Outlaws Passing Through': 'Netoliese slepiasi plėšikai',
    'Poor looting opportunities': 'Sunkiau rasti atsargų',
    "Ransackers' Post": 'Plėšikų užimtas postas',
    'Raiders on the map': 'Vietovėje yra plėšikų',
    'Scavenger Hunt': 'Atsargų paieškos',
    'Risky Community Looting': 'Bendruomenė rizikuoja ieškodama atsargų',
    'The community is growing restless and wants to leave the base to grab some supplies. The activity will cause more noise.':
        'Žmonės nerimsta ir nori išeiti iš bazės ieškoti atsargų. Nuo to kils daugiau triukšmo.',
    'Sentinel Mutation': 'Zombiai, kurie geriau mato',
    'Sentinel {Effect.ZombieTypeAlternate}': '{Effect.ZombieTypeAlternate} gerai mato, bet prastai girdi',
    'Smoke Storm': 'Tiršti dūmai',
    'Soft Skins': 'Pažeidžiami zombiai',
    '{Effect.ZombieTypeAlternate} are Easier to Kill': '{Effect.ZombieTypeAlternate} lengviau nukauti',
    'Irregular {Effect.ZombieTypeAlternate} Mutations': '{Effect.ZombieTypeAlternate} keistai mutuoja',
    'The Bullet Benefactor': 'Paslaptingas ginklų tiekėjas',
    'A mysterious patron going by the name of the "Bullet Benefactor" has left a supply of weapons and ammo for us to find.':
        'Kažkas, pasivadinęs ginklų tiekėju, paliko mums ginklų ir šovinių. Belieka juos rasti.',
    'Thick Skinned': 'Kietakailiai zombiai',
    'Regular {Effect.ZombieTypeAlternate} are Tougher': 'Įprasti {Effect.ZombieTypeAlternate} tapo atsparesni',
    'Explosive Gunk Zombies': 'Sprogstantys zombiai',
    'Zombies Explode with Gunk': 'Sprogdami zombiai aptaško aplinką',
    'The Lone Raider': 'Vienišas plėšikas',
    'Raider on the map': 'Vietovėje yra plėšikas',
    'Under the Weather': 'Bendruomenė susirgo',
    'There is a bug going around. Our community is feeling really unwell and will need some specific meds to counter the illness.':
        'Plinta liga. Mūsų žmonės prastai jaučiasi, tad reikės surasti tinkamų vaistų.',
    "Up and At 'Em": 'Jėgų antplūdis',
    'Stamina and Toughness Boost': 'Daugiau ištvermės ir atsparumo',
    'Vicious Rumors': 'Pikti gandai',
    'Zombie Burnout': 'Zombių karštinė',
    '{Effect.ZombieTypeAlternate} Hit Hard, Weak to Melee':
        '{Effect.ZombieTypeAlternate} smogia stipriai, bet prasčiau atlaiko smūgius iš arti',
    'Blood Plague': 'Kraujo maras',
    'Morale': 'Nuotaika',
    'MORALE': 'NUOTAIKA',
    'Outpost': 'Postas',
    'Influence': 'Įtaka',
    'HOME STATUS': 'BAZĖS BŪKLĖ',
    'SIEGE THREAT': 'APGULTIES GRĖSMĖ',
    '{icon:icon_stat_community}  Build beds to improve morale.':
        '{icon:icon_stat_community}  Įrenk lovų, kad pakiltų nuotaika.',
    '{icon:icon_stat_community}  Establish an outpost.':
        '{icon:icon_stat_community}  Įkurk postą.',
    'Talk to {Character.Name}': 'Pasikalbėti: {Character.Name}',
    'Call out in search of new survivors in the area.': 'Per radiją ieškok netoliese išgyvenusių žmonių.',
    'Drop 1': 'Numesti vieną',
    'Dodge Stamina Cost': 'Ištvermės sąnaudos išsisukant',
    'I hope nothing heard that.': 'Tikiuosi, niekas to negirdėjo.',
    'I hope nothing heard that!': 'Tikiuosi, niekas to negirdėjo!',
    'Yikes, too loud.': 'Oi, per garsiai!',
    'Reduced fall damage': 'Mažesnė žala krintant',
    '{input:turbo} + {input:jump} Flying Strike when facing an enemy':
        '{input:turbo} + {input:jump} Smūgis pašokus priešais priešą',
    '{input:turbo} + {input:dodge} Dodge Roll': '{input:turbo} + {input:dodge} Išsisukimas kūlvirsčiu',
    'Auto Detailer': 'Automobilių priežiūros specialistas',
    'Sewer Dweller': 'Gyveno kanalizacijoje',
    'Hi neighbors. If you have a minute, we could use a hand.':
        'Sveiki, kaimynai. Jei turite minutėlę, mums praverstų jūsų pagalba.',
    '<p>Dodging and climbing are quicker and cost less Stamina. Less damage from falling.</p>'
    '<p>{COLOR:yellow}Improve by sprinting and climbing.{/COLOR}</p>':
        '<p>Greičiau išsisukate ir lipate, tam reikia mažiau ištvermės. Griūdami patiriate mažiau žalos.</p>'
        '<p>{COLOR:yellow}Lavinkite sprintuodami ir lipdami.{/COLOR}</p>',
}


def reviewed_value(namespace, key, original, candidate):
    if key == 'Name' and namespace.startswith(WEAPON_NAMESPACES):
        return original
    if namespace.startswith('Dayton.CharacterTrait.') and '.Nicknames.' in namespace and original == 'Screamer':
        return 'Rėksnys'
    if namespace.startswith('Dayton.UISettings.LegacyManagementUIText'):
        if original == 'Recruit':
            return 'Pakviesti'
        if original == 'Retire':
            return 'Išsaugoti ateičiai'
    if namespace.startswith(('Dayton.UISettings.CharacterUIText', 'Dayton.UISettings.LegacyManagementUIText')):
        if key == 'RangedRange':
            return 'Nuotolis'
        if key in ('SalvageItem', 'SalvageDialogSalvageButton'):
            return 'Išardyti'
    if key == 'ID_ENCUMBRANCE_INFO_HEADER':
        return 'Nešamas svoris'
    return REVIEWED.get(original, candidate)
