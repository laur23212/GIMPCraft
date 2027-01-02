#!/usr/bin/env python3
# Makes the pictures of the panel "Elements": the painted ones, and those out of the templates.
"""exports: GROUPS, the program: python3 make-elements.py PHOTOS DRAWINGS [name ...]
         With names only these are made, the pictures of the others stay as they are
used_by: whoever adds an element. It writes elements/*.webp, elements/thumbs.webp and
         app/display/gimpeasystickers-pictures.h, and puts the Romanian names into po/ro.po
related: paint-pictures.py and make-more-elements.py make what is in PHOTOS, collect-drawings.py what is in DRAWINGS,
         app/display/gimpeasystickers.c shows them
rules:   one line for each element: file; source; English name; Romanian name; place; size. Sources: paint:, drawn: and
         photo: are below PHOTOS, pic: is pictures/ and layer: is in DRAWINGS. Places: c the middle, cover the whole page, fill the same in the shape of the page
         below the rest, tl t tr l r bl b br an edge of it. The size is a part of the smaller side of the page.
         Never take a file away or give it another name when a version with it is out there
agent:   claude-opus-5-6 | anthropic | 2027-01-01 | elements | created
"""

import glob
import io
import os
import re
import sys
from concurrent.futures import ThreadPoolExecutor

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
CELL, COLUMNS = 112, 16

GROUPS = (
    ('painted', 'Painted flowers', 'Flori pictate', 0.34, '''
one-peony; paint:one-peony; Pink peony; Bujor roz
one-peach-peony; paint:one-peach-peony; Peach peony; Bujor piersiciu
one-rose; paint:one-rose; Pink garden rose; Trandafir roz de grădină
one-cream-rose; paint:one-cream-rose; Cream rose; Trandafir crem
one-white-rose; paint:one-white-rose; Open white rose; Trandafir alb deschis
one-wine-rose; paint:one-wine-rose; Wine-red rose; Trandafir vișiniu
one-magnolia; paint:one-magnolia; Magnolia; Magnolie
one-tulip; paint:one-tulip; Painted tulip; Lalea pictată; c; .3
one-blossom; paint:one-blossom; Cherry blossom; Floare de cireș
one-cosmos; paint:one-cosmos; Lilac flower; Floare lila
one-anemone; paint:one-anemone; White flower; Floare albă
one-orange-flower; paint:one-orange-flower; Orange flower; Floare portocalie
one-blue-flower; paint:one-blue-flower; Forget-me-not; Nu-mă-uita
one-pansy; paint:one-pansy; Pansy; Panseluță
one-orchid; paint:one-orchid; White orchid; Orhidee albă
one-daisy; paint:one-daisy; Cheerful daisy; Margaretă veselă
large-lilac-flower; paint:large-lilac-flower; Large lilac flower; Floare mare lila
large-pink-flower; paint:large-pink-flower; Large pink flower; Floare mare roz
green-branch; paint:green-branch; Green branch; Creangă verde
dark-branch; paint:dark-branch; Dark green branch; Creangă verde-închis
eucalyptus-branch; paint:eucalyptus-branch; Painted eucalyptus; Eucalipt pictat
lavender-sprig; paint:lavender-sprig; Sprig of lavender; Fir de lavandă; c; .14
babys-breath; paint:babys-breath; Baby's breath; Floarea-miresei; c; .24
berries-branch; paint:berries-branch; Branch with berries; Creangă cu bobițe
flowering-twig; paint:flowering-twig; Flowering twig; Crenguță înflorită
pampas-grass; paint:pampas-grass; Pampas grass; Iarbă de pampas; c; .2
brown-fern; paint:brown-fern; Dried fern; Ferigă uscată
dried-palm; paint:dried-palm; Dried palm leaf; Frunză uscată de palmier
bouquet; paint:bouquet; Bouquet with a bow; Buchet cu fundă; c; .46
daisies-bunch; paint:daisies-bunch; Bunch of daisies; Mănunchi de margarete
lavender-bunch; paint:lavender-bunch; Lavender with leaves; Lavandă cu frunze; c; .26
lavender-tall; paint:lavender-tall; Bunch of lavender; Buchet de lavandă; c; .4
tulips-tall; paint:tulips-tall; Two tall tulips; Două lalele înalte; bl; .5
jug-of-tulips; paint:jug-of-tulips; Tulips in a jug; Lalele în ulcior; c; .4
'''),
    ('corners', 'Flowers for corners and edges', 'Flori pentru colțuri și margini', 0.6, '''
magnolia-corner; paint:magnolia-corner; Magnolia for a corner; Magnolie pentru colț; tl; .74
magnolia-foot; paint:magnolia-foot; Magnolia for the lower corner; Magnolie pentru colțul de jos; br; .4
spring-corner; paint:spring-corner; Cherry twigs for a corner; Crengi de cireș pentru colț; tl; .7
spring-foot; paint:spring-foot; Cherry twigs for the lower corner; Crengi de cireș pentru colțul de jos; br; .5
summer-corner; paint:summer-corner; Summer flowers for a corner; Flori de vară pentru colț; tl; .66
summer-foot; paint:summer-foot; Summer flowers for the lower corner; Flori de vară pentru colțul de jos; br; .5
autumn-corner; paint:autumn-corner; Autumn flowers for a corner; Flori de toamnă pentru colț; tl; .66
autumn-foot; paint:autumn-foot; Autumn flowers for the lower corner; Flori de toamnă pentru colțul de jos; br; .5
winter-corner; paint:winter-corner; Winter roses for a corner; Trandafiri de iarnă pentru colț; tl; .6
winter-foot; paint:winter-foot; Winter roses for the lower corner; Trandafiri de iarnă pentru colțul de jos; br; .46
white-roses-corner; paint:white-roses-corner; White roses for a corner; Trandafiri albi pentru colț; tl; .8
white-roses-side; paint:white-roses-side; Leaves for the right edge; Frunze pentru marginea dreaptă; br; .36
peonies-top; paint:peonies-top; Peonies for a corner; Bujori pentru colț; tl; .6
peonies-foot; paint:peonies-foot; Peonies with lavender; Bujori cu lavandă; bl; .6
peach-top; paint:peach-top; Peach flowers for a corner; Flori piersicii pentru colț; tr; .5
peach-foot; paint:peach-foot; Peach flowers for the lower corner; Flori piersicii pentru colțul de jos; bl; .56
pink-flowers-corner; paint:pink-flowers-corner; Pink flowers for a corner; Flori roz pentru colț; bl; .4
pink-flowers-sides; paint:pink-flowers-sides; Pink flowers left and right; Flori roz în stânga și în dreapta; c; .8
flower-corner-top; paint:flower-corner-top; Branch with a red flower; Creangă cu floare roșie; tl; .4
champagne-left; paint:champagne-left; Cream roses with leaves; Trandafiri crem cu frunze; c; .5
champagne-right; paint:champagne-right; White flowers with leaves; Flori albe cu frunze; c; .5
boho-foot; paint:boho-foot; Orchids and pampas grass; Orhidee și iarbă de pampas; br; .55
fairy-meadow; paint:fairy-meadow; Small meadow; Pajiște mică; b; 1
blossom-tree-left; paint:blossom-tree-left; Blossom tree on the left; Pom înflorit în stânga; l; .5
blossom-tree-right; paint:blossom-tree-right; Blossom tree on the right; Pom înflorit în dreapta; r; .5
'''),
    ('wreaths', 'Wreaths and frames', 'Coronițe și chenare', 0.8, '''
leaf-wreath; paint:leaf-wreath; Wreath of sage leaves; Coroniță din frunze; c; .6
blossom-wreath; paint:blossom-wreath; Blossom wreath; Coroniță de flori roz; c; .7
boho-wreath; paint:boho-wreath; Twig wreath with orchids; Coroniță boho cu orhidee; c; .8
twig-ring; paint:twig-ring; Ring of twigs; Cerc din nuiele; c; .7
heart-of-roses; pic:still-you-a; Heart of roses; Inimă din trandafiri; c; .7
winter-wreath; pic:winter-wreath-a; Winter wreath; Coroniță de iarnă; c; .7
easter-wreath; pic:easter-wreath-a; Easter wreath; Coroniță de Paște; c; .7
dove-wreath; paint:dove-wreath; Wreath with a dove; Coroniță cu porumbel; c; .7
olive-wreath; paint:olive-wreath; Olive wreath; Coroniță de măslin; c; .7
autumn-leaves-frame; layer:come-hungry~leaves; Oval of autumn leaves; Oval din frunze de toamnă; c; .8
gold-arch; drawn:gold-arch; Gold arch; Arcadă aurie; c; .7
gold-frame; layer:gold-invitation~gold; Art deco frame; Chenar art deco; c; .8
gold-wide-frame; layer:gold-place-card~gold; Wide art deco frame; Chenar art deco lat; c; .8
wooden-frame; layer:cat-not-impressed~frame; Golden picture frame; Ramă aurie de tablou; c; .7
bow-frame; layer:closed~frame; Frame with a bow; Chenar cu fundă; c; .8
blue-tiles; pic:lemon-bar-b; Frame of blue tiles; Chenar din faianță albastră; c; .86
honey-frame; pic:honey-label-a; Honey label; Etichetă de miere; c; .8
strawberry-label; layer:strawberry-jam~label; Strawberry label; Etichetă cu căpșuni; c; .8
bows-frame; pic:pink-bows-a; Frame of bows; Chenar de fundițe; c; .8
airmail; layer:postcard-back~back; Back of a postcard; Spate de carte poștală; c; .86
torn-note; layer:scrapbook~papers; Torn note; Bilet rupt; c; .5
sticky-notes; pic:desk-notes-a; Sticky notes; Bilețele adezive; c; .6
wavy-frame; pic:little-thank-you-a; Wavy frame with hearts; Chenar ondulat cu inimi; c; .7
gold-line; drawn:gold-line; Gold line with leaves; Linie aurie cu frunze; c; .5
heart-line; drawn:heart-line; Line with a heart; Linie cu inimă; c; .5
heart-with-rays; drawn:heart-with-rays; Heart with rays; Inimă cu raze; c; .3
bunting-sage; paint:bunting-sage; Green bunting; Stegulețe verzi; t; .7
deco-fans; layer:table-deco~golden-fans; Golden fans; Evantaie aurii; cover
gold-rays-frame; layer:seating-black-gold~golden-frame; Golden frame with rays; Chenar auriu cu raze; cover
blue-wavy-frame; layer:blue-bow-birthday~wavy-frame; Blue wavy frame; Chenar albastru ondulat; cover
woven-border; layer:byzantine-symposium~woven-border; Woven border; Bordură împletită; cover
wine-label; layer:table-wine-label~label; Wine label; Etichetă de vin; cover
golden-rain; layer:golden-fifty~golden-rain; Golden confetti with a frame; Confetti aurii cu chenar; cover
blue-line-bow; layer:blue-bow-birthday~bow; Blue brush bow; Fundă albastră din linie; t; .4
'''),
    ('honors', 'Diplomas and prizes', 'Diplome și premii', 0.36, '''
graduation-cap; paint:graduation-cap; Graduation cap; Tocă de absolvent
graduation-cap-red; paint:graduation-cap-red; Red graduation cap; Tocă roșie de absolvent
diploma-scroll; paint:diploma-scroll; Rolled diploma; Diplomă rulată
gold-medal; paint:gold-medal; Gold medal; Medalie de aur; t; .34
silver-medal; paint:silver-medal; Silver medal; Medalie de argint; t; .34
bronze-medal; paint:bronze-medal; Bronze medal; Medalie de bronz; t; .34
gold-cup; paint:gold-cup; Prize cup; Cupă
blue-rosette; paint:blue-rosette; Blue rosette; Rozetă albastră; c; .26
red-rosette; paint:red-rosette; Red rosette; Rozetă roșie; c; .26
green-rosette; paint:green-rosette; Green rosette; Rozetă verde; c; .26
red-wax-seal; paint:red-wax-seal; Red wax seal; Sigiliu de ceară roșie; c; .18
blue-wax-seal; paint:blue-wax-seal; Blue wax seal; Sigiliu de ceară albastră; c; .18
gold-laurels; paint:gold-laurels; Golden laurels; Lauri aurii; c; .5
green-laurels; paint:green-laurels; Green laurels; Lauri verzi; c; .5
prize-wreath; paint:prize-wreath; Prize wreath of flowers; Coroniță de premiant; c; .7
teddy-graduate; paint:teddy-graduate; Teddy with a graduation cap; Ursuleț absolvent; c; .42
brave-teddy; paint:brave-teddy; Brave teddy with a plaster; Ursuleț curajos cu plasture; c; .42
abc-blocks; paint:abc-blocks; Alphabet blocks; Cuburi cu litere
little-rocket; paint:little-rocket; Rocket; Rachetă; c; .42
ringed-planet; paint:ringed-planet; Planet with a ring; Planetă cu inel
paint-palette; paint:paint-palette; Palette with a brush; Paletă cu pensulă
chess-king; paint:chess-king; Chess king; Rege de șah; c; .22
chess-knight; paint:chess-knight; Chess knight; Cal de șah; c; .26
chef-hat; paint:chef-hat; Chef's hat; Bonetă de bucătar
whisk; paint:whisk; Whisk; Tel; c; .16
tent-and-fire; paint:tent-and-fire; Tent with a campfire; Cort cu foc de tabără; c; .6
deck-chair; paint:deck-chair; Deck chair under an umbrella; Șezlong sub umbrelă; c; .6
paw-print; paint:paw-print; Paw print; Urmă de lăbuță; c; .16
paw-prints; paint:paw-prints; Trail of paw prints; Urme de lăbuțe; c; .3
tree-of-hearts; layer:volunteer-tree~tree-of-hearts; Tree of hearts; Copac cu inimi; c; .7
clay-pots; layer:pottery-workshop~pots; Clay pots; Vase de lut; c; .6
piano-notes; layer:piano-contest~notes; Row of music notes; Șir de note muzicale; t; .9
shelf-of-books; layer:reader-of-the-year~shelf-of-books; Shelf of books; Raft cu cărți; b; 1
lane-rope; layer:swimming-lanes~lane-rope; Lane rope of a pool; Culoar de înot; c; 1
pink-ribbon; layer:dance-festival~ribbon; Pink with a satin ribbon; Roz cu panglică de satin; cover
blue-gold-corner-top; layer:merit-diploma~blue-corner; Blue and gold, upper corner; Albastru și auriu, colțul de sus; tl; .7
blue-gold-corner-foot; layer:merit-diploma~blue-corner-1; Blue and gold, lower corner; Albastru și auriu, colțul de jos; br; .7
deco-frame; layer:black-tie-excellence~frame; Golden Art Deco frame; Chenar auriu Art Deco; c; 1
ink-frame; layer:old-parchment-diploma~ink-frame; Old frame in ink; Chenar vechi în cerneală; c; 1
engraved-border; layer:engraved-certificate~engraved-border; Engraved green border; Bordură verde gravată; cover
burgundy-frame; layer:burgundy-honor~frame; Burgundy and gold frame; Chenar vișiniu cu auriu; cover
stage-microphone; paint:microphone; Microphone; Microfon; c; .3
theatre-masks; paint:theatre-masks; Theatre masks; Măști de teatru
painted-camera; paint:old-camera; Painted camera; Aparat foto pictat
milk-tooth; paint:milk-tooth; Smiling tooth; Dințișor zâmbitor
blood-drop; layer:blood-donor~drop; Drop with a heart; Picătură cu inimă; c; .7
golden-rings; layer:years-of-service~lines; Golden rings on blue; Cercuri aurii pe albastru; cover
laurel-frame; layer:honoris-causa~golden-frame; Golden frame with laurels; Chenar auriu cu lauri; c; 1
green-leaf-frame; layer:professor-emeritus~frame; Green frame with leaves; Chenar verde cu frunze; c; 1
'''),
    ('university', 'University and science', 'Universitate și știință', 0.36, '''
owl-on-books; paint:owl-on-books; Owl with a graduation cap; Bufniță cu tocă
quill-and-ink; paint:quill-and-ink; Quill and inkwell; Pană și călimară; c; .3
blue-crest; paint:blue-crest; Blue coat of arms; Blazon albastru; t; .22
burgundy-crest; paint:burgundy-crest; Burgundy coat of arms; Blazon vișiniu; t; .22
doctor-cap; paint:doctor-cap; Doctor's hat; Bonetă de doctor
old-university; paint:old-university; Old university; Universitate veche; b; .8
golden-torch; paint:golden-torch; Golden torch; Torță aurie; c; .24
microscope; paint:microscope; Microscope; Microscop
laboratory-glass; paint:laboratory-glass; Laboratory glass; Sticlărie de laborator; c; .5
dna-strand; paint:dna-strand; DNA strand; Spirală ADN; c; .24
stethoscope; paint:stethoscope; Stethoscope; Stetoscop
justice-scales; paint:justice-scales; Scales of justice; Balanța justiției
drafting-compass; paint:drafting-compass; Drafting compass; Compas; c; .24
blue-lace-border; layer:bachelor-degree~blue-border; Blue border with lace; Bordură albastră cu dantelă; cover
burgundy-star-border; layer:doctorate-diploma~burgundy-border; Burgundy border with golden flowers; Bordură vișinie cu flori aurii; cover
network-of-dots; layer:conference-speaker~network; Network of dots; Rețea de puncte; cover
hexagon-pattern; layer:student-science-session~hexagons; Pastel hexagons; Hexagoane pastelate; cover
blueprint-plan; layer:architecture-studio~blueprint; Blueprint of a house; Planul unei case; cover
court-columns; layer:moot-court~columns; Hall with columns; Sală cu coloane; cover
'''),
    ('babies', 'Babies', 'Bebeluși', 0.36, '''
stork-pink; paint:stork-pink; Stork with a baby in pink; Barză cu bebe în roz; c; .5
stork-blue; paint:stork-blue; Stork with a baby in blue; Barză cu bebe în albastru; c; .5
baby-in-pink; paint:baby-in-pink; Baby in a pink blanket; Bebe în păturică roz
baby-in-blue; paint:baby-in-blue; Baby in a blue blanket; Bebe în păturică albastră
pram-pink; paint:pram-pink; Pink pram; Căruț roz; c; .44
pram-blue; paint:pram-blue; Blue pram; Căruț albastru; c; .44
pram-sage; paint:pram-sage; Green pram; Căruț verde; c; .44
onesie-pink; paint:onesie-pink; Pink onesie; Body roz de bebe
onesie-blue; paint:onesie-blue; Blue onesie; Body albastru de bebe
onesie-striped; paint:onesie-striped; Striped onesie; Body în dungi
pacifier-coral; paint:pacifier-coral; Coral pacifier; Suzetă corai; c; .26
pacifier-blue; paint:pacifier-blue; Blue pacifier; Suzetă albastră; c; .26
baby-bottle; paint:baby-bottle; Baby bottle; Biberon; c; .2
bootees-pink; paint:bootees-pink; Pink bootees; Botoșei roz; c; .3
bootees-blue; paint:bootees-blue; Blue bootees; Botoșei albaștri; c; .3
baby-rattle; paint:baby-rattle; Rattle; Zornăitoare; c; .28
footprints-pink; paint:footprints-pink; Pink baby footprints; Urme roz de piciorușe; c; .26
footprints-blue; paint:footprints-blue; Blue baby footprints; Urme albastre de piciorușe; c; .26
crib-mobile; paint:crib-mobile; Mobile for the crib; Carusel de pătuț; t; .5
rubber-duck; paint:rubber-duck; Rubber duck; Rățușcă de cauciuc; c; .28
bear-on-the-moon; paint:bear-on-the-moon; Bear asleep on the moon; Ursuleț adormit pe lună; c; .5
baby-washing-line; paint:baby-washing-line; Baby clothes on a line; Hăinuțe de bebe pe sfoară; t; .9
rocking-horse; paint:rocking-horse; Rocking horse; Căluț balansoar
first-haircut; paint:first-haircut; Scissors and a curl; Foarfecă și buclă
'''),
    ('parties', 'Birthdays and new homes', 'Aniversări și casă nouă', 0.36, '''
birthday-cake; paint:birthday-cake; Birthday cake with candles; Tort cu lumânări; c; .46
chocolate-cake; paint:chocolate-cake; Chocolate cake; Tort de ciocolată; c; .42
white-gold-cake; paint:white-gold-cake; White and gold cake; Tort alb cu auriu; c; .42
cupcake-candle; paint:cupcake-candle; Cupcake with a candle; Brioșă cu lumânare; c; .24
gift-coral; paint:gift-coral; Coral gift; Cadou corai; c; .3
gift-blue; paint:gift-blue; Blue gift; Cadou albastru; c; .3
balloons-black-gold; paint:balloons-black-gold; Black and gold balloons; Baloane negre și aurii; c; .44
balloons-pink; paint:balloons-pink; Pink balloons; Baloane roz; c; .44
balloons-blue; paint:balloons-blue; Blue balloons; Baloane albastre; c; .44
balloons-rainbow; paint:balloons-rainbow; Colorful balloons; Baloane colorate; c; .44
wine-and-glass; paint:wine-and-glass; Bottle of wine and a glass; Sticlă de vin și pahar; c; .42
place-setting; paint:place-setting; Plate with cutlery; Farfurie cu tacâmuri; c; .44
dinosaur; paint:dinosaur; Little dinosaur; Dinozaur mic; c; .44
house-key; paint:house-key; Key of the house; Cheia casei
front-door; paint:front-door; Front door with a wreath; Ușă cu coroniță; c; .5
moving-box; paint:moving-box; Moving box; Cutie de mutare; c; .44
armchair; paint:armchair; Armchair; Fotoliu; c; .44
floor-lamp; paint:floor-lamp; Floor lamp; Lampadar
monstera; paint:monstera; Monstera in a pot; Monstera în ghiveci; c; .42
cactus; paint:cactus; Cactus in a pot; Cactus în ghiveci; c; .24
'''),
    ('goods', 'Products to sell', 'Produse de vândut', 0.36, '''
perfume-bottle; paint:perfume-bottle; Perfume bottle; Sticlă de parfum
serum-bottle; paint:serum-bottle; Bottle with a dropper; Flacon cu pipetă; c; .26
cream-jar; paint:cream-jar; Jar of cream; Borcan de cremă
candle-jar; paint:candle-jar; Candle in a glass; Lumânare în pahar
honey-jar; paint:honey-jar; Jar of honey; Borcan de miere; c; .42
coffee-bag; paint:coffee-bag; Bag of coffee; Pungă de cafea
chocolate-bar; paint:chocolate-bar; Bar of chocolate; Tabletă de ciocolată
juice-bottle; paint:juice-bottle; Bottle of juice; Sticlă de suc
painted-headphones; paint:headphones; Painted headphones; Căști pictate
wrist-watch; paint:wrist-watch; Wrist watch; Ceas de mână; c; .28
smartphone; paint:smartphone; Smartphone; Telefon; c; .32
handbag; paint:handbag; Handbag; Geantă
pizza; paint:pizza; Pizza; Pizza; c; .5
ice-cream; paint:ice-cream; Ice cream; Înghețată; c; .3
jar-of-zacusca; paint:jar-of-zacusca; Jar of vegetable spread; Borcan cu zacuscă; c; .32
jar-of-jam; paint:jar-of-jam; Jar of jam; Borcan cu dulceață; c; .32
jar-of-pickles; paint:jar-of-pickles; Jar of pickles; Borcan cu murături; c; .32
grapes; paint:grapes; Bunch of grapes; Ciorchine de struguri; c; .36
'''),
    ('school', 'School and kindergarten', 'Școală și grădiniță', 0.36, '''
backpack; paint:backpack; School backpack; Ghiozdan; c; .42
school-bus; paint:school-bus; School bus; Autobuz școlar; c; .5
school-house; paint:school-house; School building; Clădirea școlii; c; .55
blackboard-with-chalk; paint:blackboard; Blackboard with chalk; Tablă de scris cu cretă; c; .55
hand-bell; paint:hand-bell; School bell; Clopoțel de școală; c; .3
ruler-and-square; paint:ruler-and-square; Ruler and set square; Riglă și echer
crayons; paint:crayons; Wax crayons; Creioane cerate; c; .34
paint-box; paint:paint-box; Box of watercolors; Cutie cu acuarele; c; .42
spiral-notebook; paint:spiral-notebook; Spiral notebook; Caiet cu spirală; c; .34
calculator; paint:calculator; Calculator; Calculator de buzunar; c; .28
alarm-clock; paint:alarm-clock; Alarm clock; Ceas deșteptător; c; .34
light-bulb; paint:light-bulb; Shining light bulb; Bec aprins; c; .34
magnifying-glass; paint:magnifying-glass; Magnifying glass; Lupă; c; .32
telescope; paint:telescope; Telescope; Telescop; c; .42
laptop; paint:laptop; Laptop; Laptop; c; .46
stacking-rings; paint:stacking-rings; Stacking rings; Turn cu inele; c; .32
toy-train; paint:toy-train; Toy train; Trenuleț de jucărie; c; .6
little-chick; paint:little-chick; Chick in an eggshell; Pui în găoace; c; .36
handprints; paint:handprints; Colorful handprints; Urme colorate de palme; c; .42
soap-bottle; paint:soap-bottle; Bottle of soap; Sticlă cu săpun; c; .3
little-bed; paint:little-bed; Cot with a teddy; Pătuț cu ursuleț; c; .48
lunch-plate; paint:lunch-plate; Lunch plate for children; Farfurie cu prânzul; c; .34
'''),
    ('animals', 'Painted animals and fairies', 'Animale și zâne pictate', 0.4, '''
teddy-sitting; paint:teddy-sitting; Sitting teddy bear; Ursuleț care stă jos
teddy-sleeping; paint:teddy-sleeping; Sleeping teddy bear; Ursuleț adormit
teddy-hanging; paint:teddy-hanging; Teddy bear holding on; Ursuleț care se ține de baloane; c; .34
teddy-pilot; paint:teddy-pilot; Teddy bear in a plane; Ursuleț în avion; c; .5
two-teddies; paint:two-teddies; Two teddy bears; Doi ursuleți
white-dove; paint:white-dove; Dove with an olive twig; Porumbel cu ramură de măslin
elephant-sitting; paint:elephant-sitting; Elephant with a bow; Elefănțel cu fundiță; c; .5
christmas-mouse; paint:christmas-mouse; Christmas mouse; Șoricel de Crăciun
winter-fox; paint:winter-fox; Fox with a lantern; Vulpe cu felinar
spring-squirrel; paint:spring-squirrel; Squirrel with snowdrops; Veveriță cu ghiocei
easter-rabbit; paint:easter-rabbit; Easter rabbit; Iepuraș de Paște; c; .34
summer-bear; paint:summer-bear; Bear with ice cream; Urs cu înghețată; c; .34
holiday-mouse; paint:holiday-mouse; Travelling mouse; Șoricel călător
autumn-hedgehog; paint:autumn-hedgehog; Hedgehog with an umbrella; Arici cu umbrelă; c; .36
fairy-pink; paint:fairy-pink; Pink fairy; Zână roz
fairy-lilac; paint:fairy-lilac; Lilac fairy; Zână lila
fairy-gold; paint:fairy-gold; Golden fairy; Zână aurie
fairy-coral; paint:fairy-coral; Coral fairy; Zână corai
butterfly; paint:butterfly; Painted butterfly; Fluture pictat; c; .24
cow-head; paint:cow-head; Cow; Văcuță; c; .4
pig-head; paint:pig-head; Pig; Porcușor; c; .4
sheep-head; paint:sheep-head; Sheep; Oiță; c; .4
white-hen; paint:white-hen; White hen; Găină albă; c; .4
dog-head; paint:dog-head; Puppy; Cățeluș; c; .4
cat-head; paint:cat-head; Gray kitten; Pisicuță gri; c; .4
blue-whale; paint:blue-whale; Blue whale; Balenă albastră; c; .55
octopus; paint:octopus; Octopus; Caracatiță; c; .42
orange-fish; paint:orange-fish; Striped orange fish; Pește portocaliu cu dungi; c; .3
pink-fish; paint:pink-fish; Striped pink fish; Pește roz cu dungi; c; .3
painted-bee; paint:painted-bee; Painted bee; Albină pictată; c; .34
caterpillar; paint:caterpillar; Caterpillar; Omidă; c; .5
'''),
    ('things', 'Painted things', 'Obiecte pictate', 0.36, '''
balloons-bunch; paint:balloons-bunch; Bunch of balloons; Mănunchi de baloane; c; .5
heart-balloons; paint:heart-balloons; Bunch of heart balloons; Mănunchi de baloane inimă; c; .5
heart-balloon; paint:heart-balloon; Heart balloon; Balon inimă; c; .2
pink-balloon; paint:pink-balloon; Pink balloon; Balon roz; c; .16
sage-balloon; paint:sage-balloon; Green balloon; Balon verde; c; .16
cream-balloon; paint:cream-balloon; Cream balloon; Balon crem; c; .16
caramel-balloon; paint:caramel-balloon; Caramel balloon; Balon caramel; c; .16
sage-bow; paint:sage-bow; Green bow; Fundă verde
pink-satin-bow; paint:pink-satin-bow; Pink satin bow; Fundă roz de satin
white-cloud; paint:white-cloud; White cloud; Nor alb
cloud-rose; paint:cloud-rose; Pink cloud; Nor roz
cloud-sage; paint:cloud-sage; Green cloud; Nor verzui
soft-cloud; paint:soft-cloud; Soft clouds; Nori pufoși
gold-star; paint:gold-star; Gold star; Stea aurie; c; .14
gold-sparkle; paint:gold-sparkle; Gold sparkle; Sclipire aurie; c; .18
champagne-glass-left; paint:champagne-glass-left; Champagne glass, left; Pahar de șampanie, stânga; c; .26
champagne-glass-right; paint:champagne-glass-right; Champagne glass, right; Pahar de șampanie, dreapta; c; .26
champagne-bubbles; paint:champagne-bubbles; Golden bubbles; Bule aurii; c; .26
little-house; paint:little-house; Little house; Căsuță; c; .5
fence; paint:fence; White fence; Gard alb; c; .24
grass; paint:grass; Grass; Iarbă; b; 1
young-tree; paint:young-tree; Young tree; Copăcel; c; .3
dry-twig; paint:dry-twig; Autumn twig; Crenguță de toamnă; c; .24
snowy-pine; paint:snowy-pine; Snowy fir tree; Brad înzăpezit; c; .3
smiling-sun; paint:smiling-sun; Smiling sun; Soare zâmbitor
paper-plane; paint:paper-plane; Yellow paper plane; Avion galben de hârtie
books-rose; paint:books-rose; Colorful books; Cărți colorate
books-green; paint:books-green; School books; Cărți de școală
books-purple; paint:books-purple; Purple books; Cărți mov
books-navy; paint:books-navy; Blue books; Cărți albastre
books-autumn; paint:books-autumn; Brown books; Cărți maro
open-book; paint:open-book; Open book; Carte deschisă
cup-of-pencils; paint:cup-of-pencils; Smiling cup of pencils; Cană zâmbitoare cu creioane; c; .28
pencils-in-mesh; paint:pencils-in-mesh; Pencils in a holder; Creioane în suport; c; .22
pencil; paint:pencil; Pencil; Creion
globe; paint:globe; Globe; Glob pământesc; c; .28
apple; paint:apple; Apple; Măr; c; .22
round-glasses; paint:round-glasses; Reading glasses; Ochelari de citit
mug-heart; paint:mug-heart; Mug with a heart; Cană cu inimă; c; .28
mug-moustache; paint:mug-moustache; Mug with a moustache; Cană cu mustață; c; .28
two-mugs; paint:two-mugs; Two smiling mugs; Două căni zâmbitoare
yarn; paint:yarn; Balls of yarn; Gheme de lână
football; paint:football; Football; Minge de fotbal; c; .24
treble-clef; paint:treble-clef; Treble clef; Cheia sol; c; .22
music-note; paint:music-note; Music note; Notă muzicală; c; .12
music-notes; paint:music-notes; Two music notes; Două note muzicale; c; .18
music-strings; paint:music-strings; Guitar strings in blue; Corzi de chitară în albastru; c; .6
piano-keys; paint:piano-keys; Piano keys in blue; Clape de pian în albastru; b; 1
blue-splash; paint:blue-splash; Blue splash; Pată albastră
red-eggs; paint:red-eggs; Basket with red eggs; Coș cu ouă roșii; c; .5
christmas-tree; paint:christmas-tree; Christmas tree; Brad de Crăciun; c; .5
suitcase; paint:suitcase; Travel suitcase; Valiză de călătorie; c; .46
bicycle; paint:bicycle; Bicycle with flowers; Bicicletă cu flori; c; .56
little-robot; paint:little-robot; Friendly robot; Robot prietenos; c; .42
violin; paint:violin; Violin; Vioară; c; .42
wheat-sheaf; paint:wheat-sheaf; Sheaf of wheat; Snop de grâu; c; .42
sealed-envelope; paint:sealed-envelope; Envelope with a wax seal; Plic cu sigiliu de ceară; c; .48
piggy-bank; paint:piggy-bank; Piggy bank; Pușculiță; c; .42
watering-can; paint:watering-can; Watering can with flowers; Stropitoare cu flori; c; .44
cleaning-bucket; paint:cleaning-bucket; Bucket with foam; Găleată cu spumă; c; .4
scissors-and-comb; paint:scissors-and-comb; Scissors and comb; Foarfecă și pieptene; c; .36
fishing-rod; paint:fishing-rod; Fishing rod with a fish; Undiță cu pește; c; .46
firefly-lantern; paint:firefly-lantern; Jar with fireflies; Borcan cu licurici; c; .34
black-belt; paint:black-belt; Black belt; Centură neagră; c; .5
'''),
    ('folk', 'Folk patterns and hearts', 'Motive tradiționale și inimi', 0.4, '''
stitch-chain; drawn:stitch-chain; Cross-stitch with spirals; Cusătură cu spirale; c; .3
stitch-butterflies; drawn:stitch-butterflies; Cross-stitch with butterflies; Cusătură cu fluturi; c; .3
stitch-vine; drawn:stitch-vine; Cross-stitch with a vine; Cusătură cu viță; c; .3
stitch-hearts; drawn:stitch-hearts; Cross-stitch with hearts; Cusătură cu inimi; c; .3
stitch-band; drawn:stitch-band; Cross-stitch band; Bandă cusută; c; .7
folk-border; layer:folk-invitation~embroidery; Red folk border; Chenar tradițional roșu; c; .9
folk-rows; layer:folk-thank-you~embroidery; Two folk bands; Două benzi tradiționale; c; .9
tree-of-life; layer:once-upon-a-time~stitches; Stitched tree of life; Pomul vieții cusut; c; .3
heart-dots; drawn:heart-dots; Dotted heart; Inimă cu buline; c; .3
heart-rings; drawn:heart-rings; Green patterned heart; Inimă verde cu model; c; .3
heart-folk; drawn:heart-folk; Heart with flowers; Inimă cu flori; c; .3
heart-leaves; drawn:heart-leaves; Heart with leaves; Inimă cu frunze; c; .3
heart-plain; drawn:heart-plain; Turquoise heart; Inimă turcoaz; c; .3
heart-tape; drawn:heart-tape; Tape measure heart; Inimă din centimetru; c; .3
church-outline; drawn:church-outline; Church; Biserică; c; .14
glasses-outline; drawn:glasses-outline; Two glasses; Două pahare; c; .14
'''),
    ('drawings', 'Cheerful drawings', 'Desene vesele', 0.44, '''
cat-on-books; layer:book-club~books; Cat asleep on books; Pisică adormită pe cărți
cat-on-a-stack; layer:cat-on-books~books; Cat on a stack of books; Pisică pe un teanc de cărți; c; .24
running-dog; layer:close-the-gate~dog; Running dog; Câine care aleargă
bear-in-a-bowl; layer:get-well-soup~soup; Bear in a bowl of soup; Urs în castronul cu supă
giraffe; layer:giraffe~giraffe; Giraffe; Girafă; c; .24
paper-night; layer:paper-night~layers; Night of paper layers; Noapte din straturi de hârtie
embroidery-hoop; layer:craft-club~hoop; Embroidery hoop; Gherghef cu flori
hot-air-balloons; layer:hello-little-one~sky; Hot-air balloons; Baloane cu aer cald
large-rainbow; layer:hello-world~rainbow; Rainbow with clouds; Curcubeu cu nori
warm-rainbow; layer:seventies-wedding~rainbow; Rainbow with a heart; Curcubeu cu inimă
toast; layer:butter-half~toast; Toast in love; Pâini prăjite îndrăgostite
walking-coffee; layer:but-first-coffee~cup-on-a-walk; Coffee on a walk; Cafea la plimbare
cookies; layer:cookie-day~cookies; Cookies; Fursecuri
large-cake; layer:too-early-for-cake~cake; Cake on a table; Tort pe masă
party; layer:happy-birthday~party; Cake and balloons; Tort și baloane
gift; layer:win-this~gift; Pink gift; Cadou roz; c; .3
letter; layer:email-header~letter; Love letter in the air; Scrisoare de dragoste în zbor
tools; layer:fix-it~tools; Screwdriver and wrench; Șurubelniță și cheie; c; .3
double-bass; layer:jazz-night~double-bass; Double bass; Contrabas
stones; layer:spa-voucher~stones; Stones and leaves; Pietre și frunze
beach; layer:sea-you-soon~beach; Beach; Plajă
badges; layer:sticker-sheet~stickers; Six round stickers; Șase abțibilduri rotunde; c; .6
christmas-tags; layer:gift-tags~tags; Christmas tags; Etichete de Crăciun; c; .7
fairy-lights; layer:timeline~line; Line of flowers; Șir de flori; c; .8
market-awning; layer:saturday-market~awning; Striped awning; Copertină în dungi; t; 1
tulips-in-ink; layer:tuesday-flowers~bunch; Three drawn tulips; Trei lalele desenate; c; .36
yellow-bolt; layer:versus~lightning; Large lightning; Fulger mare; c; .24
planet; layer:star-novel~orbit; Planet with orbits; Planetă cu orbite
retro-flower; layer:print-fair~shapes; Retro flower; Floare retro
mimosa; pic:eighth-of-march-a; Mimosa; Mimoză
ink-bouquet; pic:ink-invitation-a; Bouquet with colored flowers; Buchet desenat, colorat; c; .36
ink-flowers; pic:ink-menu-a; Three drawn flowers; Trei flori desenate
ink-red-flower; pic:ink-quote-a; Drawn red flower; Floare roșie desenată; c; .26
lemons; pic:restaurant-menu-a; Lemons with leaves; Lămâi cu frunze
bread; pic:good-bread-a; Loaf of bread; Pâine
popcorn; pic:movie-night-a; Popcorn; Floricele de porumb; c; .28
mountain-badge; pic:highline-a; Mountain badge; Insignă cu munți; c; .36
wedding-car; pic:just-married-a; Wedding car; Mașina mirilor; c; .6
new-house; pic:we-moved-a; House with a cat; Casă cu pisică; c; .5
little-shop; pic:we-are-open-a; Little shop; Magazin mic; c; .5
villa; pic:villa-invitation-a; Villa with cypresses; Vilă cu chiparoși; c; .7
polaroids; pic:photo-guest-book-a; Camera and photos; Aparat foto și poze; c; .6
cake-and-glasses; pic:forty-a; Cake and two glasses; Tort și două pahare; c; .5
'''),
    ('real', 'Cut out of photos and old paintings', 'Decupaje din poze și picturi vechi', 0.42, '''
real-gerbera; photo:bloom-1; Real gerbera; Gerbera reală
real-gazania; photo:bloom-2; Real gazania; Gazania reală
real-camellia; photo:camellia-invitation-1; Real camellia; Camelie reală
real-white-flower; photo:white-flower-save-the-date-1; Real white flower; Floare albă reală
old-tulip; photo:tulip-cut; Old painted tulip; Lalea din pictură veche
old-poppy; photo:poppy-letter-1; Old painted poppy; Mac din pictură veche; c; .34
old-cornflower; photo:poppy-letter-2; Old painted cornflower; Albăstrea din pictură veche; c; .26
old-daisies; photo:wild-flowers-4; Old painted daisies; Margarete din pictură veche; c; .3
old-thistle; photo:wild-flowers-5; Old painted thistle; Scaiete din pictură veche; c; .3
old-mallow; photo:wild-flowers-7; Old painted mallow; Nalbă din pictură veche; c; .3
old-cranesbill; photo:wild-flowers-8; Old painted cranesbill; Ciocul-berzei din pictură veche; c; .3
old-foxglove; photo:wildflower-thank-you-1; Old painted foxglove; Degețel din pictură veche; c; .22
old-scabious; photo:wild-flowers-12; Old painted scabious; Mușcatul-dracului din pictură veche; c; .26
old-toadflax; photo:wild-flowers-11; Old painted toadflax; Linariță din pictură veche; c; .24
kingfisher; photo:birds-1; Kingfisher; Pescăruș albastru
raven; photo:nevermore-1; Raven; Corb
fox; photo:wild-1; Real fox; Vulpe reală
shiba; photo:good-boy-1; Shiba dog; Câine shiba
guitar; photo:unplugged-1; Guitar; Chitară; c; .3
old-books; photo:read-more-books-1; Old books; Cărți vechi
old-camera; photo:slow-photos-1; Old camera; Aparat foto vechi
typewriter; photo:write-it-down-1; Typewriter; Mașină de scris
radio; photo:on-air-1; Old radio; Radio vechi
headphones; photo:worth-it-1; Headphones; Căști audio
iced-tea; photo:served-cold-1; Iced tea; Ceai cu gheață
cocktail; photo:spritz-oclock-1; Cocktail; Cocteil; c; .26
tomatoes; photo:ripe-today-1; Tomatoes; Roșii
pasta; photo:pasta-thursday-1; Plate of pasta; Farfurie cu paste
easter-egg; photo:egg-hunt-1; Painted egg; Ou pictat; c; .26
sneakers; photo:walk-it-off-1; Sneakers; Teniși
dumbbells; photo:lift-something-1; Dumbbells; Gantere
'''),
    ('scenes', 'Backgrounds', 'Fundaluri', 1.0, '''
wash-rose; paint:page-rose; Pink watercolor edge; Margine acuarelă roz; fill
wash-peach; paint:page-peach; Peach watercolor edge; Margine acuarelă piersică; fill
wash-yellow; paint:page-yellow; Yellow watercolor edge; Margine acuarelă galbenă; fill
wash-mint; paint:page-mint; Mint watercolor edge; Margine acuarelă mentă; fill
wash-teal; paint:page-teal; Turquoise watercolor edge; Margine acuarelă turcoaz; fill
wash-blue; paint:page-blue; Blue watercolor edge; Margine acuarelă albastră; fill
wash-lilac; paint:page-lilac; Lilac watercolor edge; Margine acuarelă lila; fill
wash-sand; paint:page-sand; Sand watercolor edge; Margine acuarelă nisip; fill
paper-cream; paint:paper-cream; Cream watercolor; Acuarelă crem; cover
paper-beige; paint:paper-beige; Beige watercolor; Acuarelă bej; cover
paper-blush; paint:paper-blush; Blush watercolor; Acuarelă somon; cover
paper-rust; paint:paper-rust; Rust watercolor; Acuarelă ruginie; cover
paper-pink; paint:paper-pink; Pink watercolor; Acuarelă roz; cover
paper-sage; paint:paper-sage; Sage watercolor; Acuarelă verde-salvie; cover
paper-ice; paint:paper-ice; Ice-blue watercolor; Acuarelă bleu; cover
wild-arch; paint:wild-arch; Wild flowers all around; Flori de câmp de jur împrejur; cover
gold-dust; paint:gold-dust; Gold dust; Praf auriu; cover
aida-cloth; drawn:aida-cloth; Cloth for cross-stitch; Pânză de cusut; cover
scene-christmas; paint:scene-christmas-large; Winter forest in the sun; Pădure de iarnă în soare; cover
scene-winter; paint:scene-winter-large; Snowfall with fir trees; Ninsoare cu brazi; cover
scene-spring; paint:scene-spring-large; Spring meadow; Pajiște de primăvară; cover
scene-easter; paint:scene-easter-large; Village church in spring; Biserică de sat primăvara; cover
scene-summer; paint:scene-summer-large; Summer at the sea; Vară la mare; cover
scene-mountains; paint:scene-mountains-large; Path to the mountains; Cărare spre munți; cover
scene-autumn; paint:scene-autumn-large; Autumn forest; Pădure de toamnă; cover
mountain-goal; paint:quote-mountain-large; Flag on the summit; Steag pe vârf; b; 1
lighthouse; paint:quote-lighthouse-large; Lighthouse; Far; b; 1
orange-rays; layer:admit-one~rays; Orange rays; Raze portocalii; cover
pink-stripes; layer:bake-sale~stripes; Pink stripes; Dungi roz; cover
mint-stripes; layer:first-sip~stripes; Mint stripes; Dungi mentă; cover
map-lines; layer:card-hills~lines-of-a-map; Lines of a map; Linii de hartă; cover
blue-gingham; layer:grandmas-recipe~cloth; Blue gingham; Pânză în carouri albastre; cover
snow-village; pic:carols-a; Christmas village; Sat de Crăciun; cover
winter-trees; pic:winter-wedding-a; Snow and fir trees at night; Zăpadă și brazi noaptea; cover
forest-mushrooms; pic:forest-party-a; Forest with mushrooms; Pădure cu ciuperci; cover
cornflower-meadow; pic:meadow-invitation-b; Cornflower meadow; Pajiște cu albăstrele; cover
evening-hills; pic:yoga-in-the-park-a; Hills in the evening; Dealuri seara; b; 1
color-clouds; pic:rest-is-work-a; Clouds of color; Nori de culoare; cover
old-parchment; paint:old-parchment; Old parchment; Pergament vechi; cover
blackboard; layer:maths-olympiad~blackboard; Blackboard; Tablă de școală; cover
starry-space; layer:little-scientist~space; Starry space; Spațiu cu stele; cover
football-pitch; layer:top-scorer~pitch; Football pitch; Teren de fotbal; cover
pool-water; layer:swimming-lanes~water; Waves of a pool; Valuri de bazin; cover
sunset-mountains; layer:summer-camp~mountains; Mountains at sunset; Munți la apus; cover
seaside; layer:happy-pensioner~seaside; Quiet beach; Plajă liniștită; cover
candy-border; layer:santas-helper~candy-border; Candy cane border; Bordură de acadea; cover
red-gingham; layer:golden-chef~tablecloth; Red checked tablecloth; Față de masă în carouri roșii; cover
retro-sunrise; layer:dad-of-the-year~sunrise; Retro sunrise; Răsărit retro; cover
facets; layer:facets-participation~facets; Turquoise facets; Fațete turcoaz; r; .9
brush-strokes; layer:drawing-contest~brush-strokes; Rainbow brush strokes; Tușe de pensulă curcubeu; cover
green-gold-cloth; layer:summa-cum-laude~green-cloth; Dark green with a golden frame; Verde închis cu chenar auriu; cover
theatre-curtain; layer:theatre-festival~curtain; Theatre curtain; Cortină de teatru; cover
concert-lights; layer:singing-contest~stage; Lights of a stage; Lumini de scenă; cover
sunny-hills; layer:academic-summer-school~sunny-hills; Sunny hills; Dealuri însorite; cover
cork-board-notes; layer:best-colleague~cork-board; Cork board with notes; Panou de plută cu bilețele; cover
pixel-night; layer:hackathon-winner~pixel-night; Night in pixels; Noapte în pixeli; cover
pink-baby-gingham; layer:its-a-girl~checks; Pink gingham page; Pagină în carouri roz; cover
blue-baby-gingham; layer:its-a-boy~checks; Blue gingham page; Pagină în carouri bleu; cover
soft-sky; layer:shower-in-the-clouds~sky; Soft sky with clouds; Cer pal cu nori; cover
party-stripes; layer:turning-one~party; Stripes with bunting; Dungi cu stegulețe; cover
pink-silk; layer:perfume-poster~silk; Pink silk; Mătase roz; cover
honeycomb; layer:honey-poster~honeycomb; Honeycomb; Fagure de miere; cover
melted-chocolate; layer:chocolate-poster~melted-chocolate; Melted chocolate; Ciocolată topită; cover
orange-slices; layer:juice-poster~oranges; Slices of orange; Felii de portocală; cover
neon-wall; layer:neon-eighteen~neon-wall; Neon on a brick wall; Neon pe zid de cărămidă; cover
sunset-blur; layer:sunset-lunch~colors-of-the-evening; Colors of the evening; Culorile serii; cover
pastel-light; layer:phone-launch~color-light; Pastel light; Lumină pastel; cover
wooden-wall; layer:seating-hanging-cards~wood-and-string; Wood with strings; Lemn cu sfori; cover
airmail-postcard; layer:table-city-postcard~postcard; Airmail postcard; Carte poștală par avion; cover
geometric-shapes; layer:best-poster-award~shapes; Geometric shapes; Forme geometrice; r; .9
blue-waves; layer:conference-blue-waves~waves; Blue waves; Valuri albastre; b; 1
tall-buildings; layer:architecture-talks~city; Colorful buildings; Clădiri colorate; b; 1
living-room; layer:plants-housewarming~room; Room with a window; Cameră cu fereastră; cover
soft-jungle; layer:name-poster~jungle; Soft green jungle; Junglă verde pală; cover
green-blackboard; layer:first-school-day~blackboard; Green blackboard; Tablă verde de școală; cover
theater-curtain; layer:kindergarten-show~stage; Stage with a red curtain; Scenă cu cortină roșie; cover
planets-page; layer:solar-system~planets; Sun and planets; Soarele și planetele; cover
mountains-and-sea; layer:water-cycle~landscape; Mountains, river and sea; Munți, râu și mare; cover
disco-dance-floor; layer:freshers-ball~dance-floor; Dance floor with a mirror ball; Ring de dans cu glob; cover
arches-and-columns; layer:public-lecture~hall; Red arches and blue columns; Arcade roșii și coloane albastre; b; 1
searchlight-night; layer:museum-night~night; Night with searchlights; Noapte cu reflectoare; cover
harvest-hills; layer:harvest-day~hills; Hills at harvest; Dealuri la recoltă; cover
christmas-town; layer:christmas-market~town; Christmas market at night; Târg de Crăciun noaptea; cover
misty-firs; layer:forest-cleanup~forest; Fir forest in the morning; Pădure de brazi dimineața; cover
green-rows; layer:farming-forum~field; Field with green rows; Câmp cu rânduri verzi; cover
neon-road; layer:night-drive~road; Neon road at night; Drum cu neoane noaptea; cover
deep-sea; layer:deep-whale~sea; Depth of the sea; Adâncul mării; cover
stained-window; layer:stained-glass~glass; Stained glass; Vitraliu colorat; c; .8
'''),
)


def rows(text):
    for line in text.strip().split('\n'):
        part = [v.strip() for v in line.split(';')]
        if part[2] != 'x':
            yield part[0], part[1], part[2], part[3], part[4] if len(part) > 4 else 'c', float(part[5]) if len(part) > 5 else None


def read(source, photos, drawings):
    kind, name = source.split(':')
    if kind == 'layer':
        found = sorted(glob.glob(os.path.join(drawings, '%s~*~%s.png' % tuple(name.split('~')))))
        return Image.open(found[0]).convert('RGBA')
    if kind == 'drawn':
        import gi
        gi.require_version('GdkPixbuf', '2.0')
        from gi.repository import GdkPixbuf
        done = GdkPixbuf.Pixbuf.new_from_file(os.path.join(photos, 'drawn', name + '.svg')).save_to_bufferv('png', [], [])[1]
        return Image.open(io.BytesIO(done)).convert('RGBA')
    folder = {'paint': os.path.join(photos, 'paint'), 'photo': photos, 'pic': os.path.join(HERE, 'pictures')}[kind]
    for ending in ('.png', '.webp', '.jpg'):
        if os.path.exists(os.path.join(folder, name + ending)):
            return Image.open(os.path.join(folder, name + ending)).convert('RGBA')
    raise FileNotFoundError(source)


def make(job):
    name, source, place, photos, drawings, again = job
    large = '-large' in source
    if not again:
        with Image.open(os.path.join(HERE, 'elements', name + '.webp')) as there:
            picture = there.convert('RGBA')
        return small(picture, place, large), picture.size
    picture = read(source, photos, drawings)
    if place not in ('cover', 'fill'):
        box = picture.getchannel('A').point(lambda v: 255 if v > 3 else 0).getbbox()
        picture = picture.crop(box)
    if place == 'fill':
        # the blur of the paint is paler in the last pixels
        picture = picture.crop((16, 16, picture.width - 16, picture.height - 16))
    largest = 3000 if large else 1400 if place in ('cover', 'fill') else 1000
    if max(picture.size) > largest:
        picture.thumbnail((largest, largest), Image.LANCZOS)
    picture.save(os.path.join(HERE, 'elements', name + '.webp'), quality=80, alpha_quality=90, method=6)
    return small(picture, place, large), picture.size


def small(picture, place, large):
    """What the panel shows"""
    thumb = picture.copy()
    if place in ('cover', 'fill'):
        # a page of it, on white
        w = min(thumb.width, thumb.height * 3 // 4)
        h = min(thumb.height, w * 4 // 3)
        top = int((thumb.height - h) * .7) if large else 0
        thumb = thumb.crop((0, top, w, top + h))
        page = Image.new('RGBA', thumb.size, '#ffffff')
        page.alpha_composite(thumb)
        thumb = page
    thumb.thumbnail((CELL - 4, CELL - 4), Image.LANCZOS)
    return thumb


def translate(names):
    """Adds what po/ro.po does not have yet"""
    path = os.path.join(HERE, '..', 'po', 'ro.po')
    with open(path, encoding='utf-8') as file:
        text = file.read()
    added = 0
    for context, english, romanian in names:
        entry = ('msgctxt "%s"\n' % context if context else '') + 'msgid "%s"\n' % english
        if ('\n\n' + entry not in text) and not re.search(r'\n#[^\n]*\n' + re.escape(entry), text):
            text = text.rstrip('\n') + '\n\n#: app/display/gimpeasystickers-pictures.h\n' + entry + 'msgstr "%s"\n' % romanian
            added += 1
    with open(path, 'w', encoding='utf-8') as file:
        file.write(text)
    print(added, 'names added to ro.po')


if __name__ == '__main__':
    photos, drawings = sys.argv[1:3]
    names = sys.argv[3:]
    os.makedirs(os.path.join(HERE, 'elements'), exist_ok=True)
    everything = [(group, *row) for group, _, _, _, text in GROUPS for row in rows(text)]
    assert len({e[1] for e in everything}) == len(everything), 'a name is used twice'
    with ThreadPoolExecutor(10) as pool:
        done = list(pool.map(make, [(e[1], e[2], e[5], photos, drawings, not names or e[1] in names) for e in everything]))
    sheet = Image.new('RGBA', (COLUMNS * CELL, -(-len(done) // COLUMNS) * CELL))
    for i, (thumb, _) in enumerate(done):
        sheet.paste(thumb, (i % COLUMNS * CELL + (CELL - thumb.width) // 2, i // COLUMNS * CELL + (CELL - thumb.height) // 2))
    sheet.save(os.path.join(HERE, 'elements', 'thumbs.webp'), quality=82, method=6)
    wanted = {e[1] + '.webp' for e in everything} | {'thumbs.webp'}
    for old in set(os.listdir(os.path.join(HERE, 'elements'))) - wanted:
        os.unlink(os.path.join(HERE, 'elements', old))

    lines = ['/* The pictures among the elements. Made by design-templates/make-elements.py,', ' * do not edit.', ' */', '',
             '#define PICTURE_CELL    %d' % CELL, '#define PICTURE_COLUMNS %d' % COLUMNS, '']
    number = 0
    for group, _, _, size, text in GROUPS:
        lines += ['static const Sticker %s[] =' % group, '{']
        for name, _, english, _, place, own in rows(text):
            w, h = done[number][1]
            lines.append('  { NC_("sticker", "%s"), %d, %d, NULL,\n    "%s", %d, STICKER_%s, %.2f },' % (
                english, w, h, name, number, {'c': 'MIDDLE', 'cover': 'COVER', 'fill': 'FILL', 'tl': 'TOP_LEFT', 't': 'TOP', 'tr': 'TOP_RIGHT', 'l': 'LEFT', 'r': 'RIGHT',
                                              'bl': 'BOTTOM_LEFT', 'b': 'BOTTOM', 'br': 'BOTTOM_RIGHT'}[place], own or size))
            number += 1
        lines += ['};', '']
    with open(os.path.join(HERE, '..', 'app', 'display', 'gimpeasystickers-pictures.h'), 'w') as file:
        file.write('\n'.join(lines))
    translate([(None, english, romanian) for _, english, romanian, _, _ in GROUPS] + [('sticker', e[3], e[4]) for e in everything])
    size = sum(os.path.getsize(os.path.join(HERE, 'elements', name)) for name in wanted)
    print('%d elements in %d groups, %.1f MB' % (len(done), len(GROUPS), size / 1e6))
