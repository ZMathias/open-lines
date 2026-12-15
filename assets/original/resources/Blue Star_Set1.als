<?xml version="1.0" ?>
<!DOCTYPE fscript SYSTEM "finity.dtd"> 
<fscript>

<!--resource script for Arcade Lines-->
<!--Blue Star Set 1-->
<stringmap>

<!-- Maximale Anzahl der Vorschaubälle-->
<string key="max_preview_size" value="8" />
   
<!-- anzahl der verschiedenen groessen dieses grafiksets-->
    <string key="nr_of_size_sets" value="3"/>

<!-- Groesse des Spielbrettes -->
    <string key="set3_background_sizex" value="1273"/>
    <string key="set3_background_sizey" value="890"/>
    <string key="set2_background_sizex" value="913"/>
    <string key="set2_background_sizey" value="638"/>
    <string key="set1_background_sizex" value="578"/>
    <string key="set1_background_sizey" value="404"/>

<!-- Spielsteine: Groesse der einzelnen Spielsteine -->    
    <string key="set1_size" value="36"/>
 
<!-- Spielsteine: Offsets von der Ballmitte aus gesehen, die ein Spezialeffekt am Ball (z.b. Glitzereffekt) hat-->
    <string key="set1_ballsfx1offsetx" value="-3"/>
    <string key="set1_ballsfx1offsety" value="-3"/>    

<!-- Spielfeldposition -->
    <string key="set1_boardx" value="153"/>
    <string key="set1_boardy" value="53"/>
    
<!-- Vorschau: Position der Baelle -->
    <string key="set1_previewx" value="527"/>
    <string key="set1_previewy" value="85"/>

    <string key="set1_previewgap" value="3"/>


<!-- Vorschau: Position der Beschriftung-->
    <string key="set1_previewcaption0x" value="499"/>
    <string key="set1_previewcaption0y" value="14"/>    
    <string key="set1_previewcaption2000x" value="491"/>
    <string key="set1_previewcaption2000y" value="10"/>   


<!-- Punkteanzeige: Position der Zahlen -->
    <string key="set1_scorex" value="72"/>
    <string key="set1_scorey" value="139"/>     


<!-- Punkteanzeige: Postion der Beschriftung -->
    <string key="set1_scorecaption0x" value="25"/>
    <string key="set1_scorecaption0y" value="90"/>    
    <string key="set1_scorecaption2000x" value="22"/>
    <string key="set1_scorecaption2000y" value="84"/>   


<!-- Zeitanzeige: Position der Zahlen-->
    <string key="set1_timex" value="72"/>
    <string key="set1_timey" value="224"/> 
    
<!-- Zeitanzeige: Position der Beschriftung-->  
    <string key="set1_timecaption0x" value="18"/>
    <string key="set1_timecaption0y" value="170"/>    
    <string key="set1_timecaption2000x" value="14"/>
    <string key="set1_timecaption2000y" value="170"/>   

 
<!-- Zeitanzeige: Position fuer den Bewellrand -->
    <string key="set1_timebewellx" value="8"/>
    <string key="set1_timebewelly" value="200"/> 

  
<!-- Titelschriftzug: Position-->
    <string key="set1_title0x" value="3"/>
    <string key="set1_title0y" value="4"/>    
 <!--deutsch-->
    <string key="set1_title2000x" value="3"/>
    <string key="set1_title2000y" value="4"/>        
    
<!--Musik und Sound: Position der Knoepfe-->
<!--erst Sound dann Musik-->
    <string key="set1_soundbuttonx" value="30"/>
    <string key="set1_soundbuttony" value="340"/> 
    <string key="set1_musicbuttonx" value="70"/>
    <string key="set1_musicbuttony" value="340"/>
    
<!--hint offer: position - achtung position ist mittig angegeben -->
    <string key="set1_hintofferx" value="419"/>
    <string key="set1_hintoffery" value="24"/> 


<!--Buy Now Button: position-->
    <string key="set1_ordernow0x" value="24"/>
    <string key="set1_ordernow0y" value="262"/> 
    <string key="set1_ordernow2000x" value="24"/>
    <string key="set1_ordernow2000y" value="262"/>     

   
<!--wie wird die animation fuer die selection abgespielt? forward fuer forwaerts , irgendwas anderes fuer hin-zureueck-->
<string key="selection_playmode" value="hinzurueck"/>
<!--wo wird die animation fuer die selection abgespielt? above fuer drueber , sonst drunter-->
<string key="selection_glow_pos" value="below"/>

</stringmap>

<jpgtoalpha16>
    <alpha name="bluestar_set1_alphas.tga" priority="low"/>        
    <alpha name="bluestar_set3_A_fonts.tga"/>        
    <alpha name="bluestar_cloud_a.tga"/>   
</jpgtoalpha16>

    
<alphacollection name="set1_alphacollection" alphares="bluestar_set1_alphas.tga" >
<!--IMPORTANT: a space must be represented as _ in the script-->
  <alphacollectionitem   coords="0,0,36,36" name="set1_A_3x.jpg"></alphacollectionitem> 
  <alphacollectionitem   coords="36,0,72,36"  name="set1_A_6x.jpg"></alphacollectionitem> 
  <alphacollectionitem   coords="72,0,108,36"  name="set1_A_9x.jpg"></alphacollectionitem> 
  <alphacollectionitem   coords="108,0,144,36"  name="set1_A_eimer.jpg"></alphacollectionitem> 
  <alphacollectionitem   coords="144,0,180,36" name="set1_A_dynamite.jpg"></alphacollectionitem> 
  <alphacollectionitem   coords="180,0,216,36"  name="set1_A_hourglass.jpg"></alphacollectionitem> 
  <alphacollectionitem   coords="216,0,252,36"  name="set1_ballmask.jpg" priority="high"></alphacollectionitem>   
  <alphacollectionitem   coords="252,0,288,36"  name="set1_A_propeller2.jpg" priority="low"></alphacollectionitem>   
  <alphacollectionitem   coords="288,0,324,36"  name="set1_A_propeller3.jpg" priority="low"></alphacollectionitem>   
  <alphacollectionitem   coords="0,36,36,72"  name="set1_A_propeller0.jpg"></alphacollectionitem> 	 
  <alphacollectionitem   coords="36,36,72,72"  name="set1_A_propeller1.jpg" priority="low"></alphacollectionitem>   
  <alphacollectionitem   coords="72,36,108,72"  name="set1_A_propeller4.jpg" priority="low"></alphacollectionitem>   
  <alphacollectionitem   coords="108,36,144,72"  name="set1_A_magnet.jpg" priority="low"></alphacollectionitem>   
</alphacollection>

<jpgtodib>
	<jpgres name="bluestar_fonts.tga"/>	
	<jpgres name="bluestar_set1_balls.tga"/>
	<jpgres name="bluestar_set3_background.tga"/>
	<jpgres name="bluestar_set1_glowstill.tga"/>
	<jpgres name="bluestar_set1_glitzern2.tga" blitmode="additive"/>		
	<jpgres name="bluestar_set1_particle.tga"/>		
	<jpgres name="bluestar_schriftzug.tga"/>
	<jpgres name="bluestar_cloud.tga" alpha="bluestar_cloud_a.tga"/>
</jpgtodib>





<dibcollection name="set1_ballscollection" dibres="bluestar_set1_balls.tga" >
<!--IMPORTANT: a space must be represented as _ in the script-->
  <dibcollectionitem   coords="0,0,36,36" name="set1_yellow.jpg" alpha="set1_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="36,0,72,36" name="set1_white.jpg" alpha="set1_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="72,0,108,36" name="set1_twocolorredorange.jpg" alpha="set1_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="108,0,144,36" name="set1_twocolorgreenyellow.jpg" alpha="set1_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="144,0,180,36" name="set1_twocolorbluewhite.jpg" alpha="set1_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="180,0,216,36" name="set1_green.jpg" alpha="set1_ballmask.jpg"></dibcollectionitem> 

  <dibcollectionitem   coords="0,36,36,72" name="set1_red.jpg" alpha="set1_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="36,36,72,72" name="set1_purple.jpg" alpha="set1_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="72,36,108,72" name="set1_orange.jpg" alpha="set1_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="108,36,144,72" name="set1_lblue.jpg" alpha="set1_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="144,36,180,72" name="set1_joker.jpg" alpha="set1_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="180,36,216,72" name="set1_black.jpg" alpha="set1_ballmask.jpg"></dibcollectionitem> 

  <dibcollectionitem   coords="0,72,36,108" name="set1_3x.jpg" alpha="set1_A_3x.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="36,72,72,108" name="set1_6x.jpg" alpha="set1_A_6x.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="72,72,108,108" name="set1_9x.jpg" alpha="set1_A_9x.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="108,72,144,108" name="set1_dynamite.jpg" alpha="set1_A_dynamite.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="144,72,180,108" name="set1_eimer.jpg" alpha="set1_A_eimer.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="180,72,216,108" name="set1_blue.jpg" alpha="set1_ballmask.jpg"></dibcollectionitem> 

  <dibcollectionitem   coords="0,108,36,144" name="set1_empty.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="36,108,72,144" name="set1_explosion0.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="72,108,108,144" name="set1_explosion1.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="108,108,144,144" name="set1_explosion2.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="144,108,180,144" name="set1_explosion3.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="180,108,216,144" name="set1_explosion4.jpg" priority="low"></dibcollectionitem> 
  
  <dibcollectionitem   coords="0,144,36,180" name="set1_explosion5.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="36,144,72,180" name="set1_explosion6.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="72,144,108,180" name="set1_explosion7.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="108,144,144,180" name="set1_explosion8.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="144,144,180,180" name="set1_explosion9.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="180,144,216,180" name="set1_explosion10.jpg" priority="low"></dibcollectionitem> 

  <dibcollectionitem   coords="0,180,36,216" name="set1_explosion11.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="36,180,72,216" name="set1_explosion12.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="72,180,108,216" name="set1_explosion13.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="108,180,144,216" name="set1_hourglass.jpg" priority="low" alpha="set1_A_hourglass.jpg"></dibcollectionitem>     
  <dibcollectionitem   coords="144,180,180,216" name="set1_propeller0.jpg" priority="low" alpha="set1_A_propeller0.jpg"></dibcollectionitem>       
  <dibcollectionitem   coords="180,180,216,216" name="set1_propeller1.jpg" priority="low" alpha="set1_A_propeller1.jpg"></dibcollectionitem>       

  <dibcollectionitem   coords="0,216,36,252" name="set1_propeller2.jpg" priority="low" alpha="set1_A_propeller2.jpg"></dibcollectionitem>       
  <dibcollectionitem   coords="36,216,72,252" name="set1_propeller3.jpg" priority="low" alpha="set1_A_propeller3.jpg"></dibcollectionitem>       
  <dibcollectionitem   coords="72,216,108,252" name="set1_propeller4.jpg" priority="low" alpha="set1_A_propeller4.jpg"></dibcollectionitem>       
  <dibcollectionitem   coords="108,216,144,252" name="set1_magnet.jpg" priority="low" alpha="set1_A_magnet.jpg"></dibcollectionitem>       
  <dibcollectionitem   coords="144,216,180,252" name="set1_emptyhigh.jpg" priority="low"></dibcollectionitem>       
 </dibcollection>


<transformeddib>
<transformedres name="set1_background.jpg" source="bluestar_set3_background.tga" scale="454" rotation="0"  hue="0" saturation="0" value="0" red="0" green="0" blue="0" priority="low"/>
</transformeddib>


<dibcollection name="set1_boardcollection" dibres="bluestar_set3_background.tga" >
<dibcollectionitem   coords="343,590,442,643" name="set1_ordernow0.jpg" priority="low"/> 
<dibcollectionitem   coords="343,531,442,584" name="set1_ordernow2000.jpg" priority="low"/>
<dibcollectionitem   coords="647,493,714,530" name="set1_previewcaption0.jpg" priority="low"/>
<dibcollectionitem   coords="647,449,714,486" name="set1_previewcaption2000.jpg" priority="low"/>
<dibcollectionitem   coords="723,486,808,512" name="set1_scorecaption0.jpg" priority="low"/>
<dibcollectionitem   coords="723,453,808,480" name="set1_scorecaption2000.jpg" priority="low"/>
<dibcollectionitem   coords="814,486,919,513" name="set1_timecaption0.jpg" priority="low"/>
<dibcollectionitem   coords="814,452,919,479" name="set1_timecaption2000.jpg" priority="low"/>
<dibcollectionitem   coords="1008,200,1046,238" name="set1_soundbutton_enabled.jpg" priority="low"/>
<dibcollectionitem   coords="1008,122,1046,158" name="set1_soundbutton_disabled.jpg" priority="low"/>
<dibcollectionitem   coords="1008,239,1046,277" name="set1_musicbutton_enabled.jpg" priority="low"/>
<dibcollectionitem   coords="1008,161,1046,198" name="set1_musicbutton_disabled.jpg" priority="low"/>
</dibcollection>


<dibcollection name="set3_backgroundcollection" dibres="bluestar_set3_background.tga" >
<dibcollectionitem   coords="19,257,300,360" name="set3_timebewell.jpg"></dibcollectionitem> 
</dibcollection>

<transformeddib>
<transformedres name="set1_timebewell.jpg" source="set3_timebewell.jpg" scale="454" rotation="0"  hue="0" saturation="0" value="0" red="0" green="0" blue="0" priority="low"/>
</transformeddib>



<dibcollection name="titlecollection" dibres="bluestar_schriftzug.tga" >
<dibcollectionitem   coords="294,272,413,339" name="set1_title0.jpg" priority="low"/>
<dibcollectionitem   coords="418,272,537,339" name="set1_title2000.jpg" priority="low"/>
</dibcollection>



<animations>
	<transformanimation name="set1_orange_plopping_up.jpg" steps="16" priority="middle" source="set1_orange.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set1_red_plopping_up.jpg" steps="16" priority="middle" source="set1_red.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set1_green_plopping_up.jpg" steps="16" priority="middle" source="set1_green.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>	
	<transformanimation name="set1_yellow_plopping_up.jpg" steps="16" priority="middle" source="set1_yellow.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set1_blue_plopping_up.jpg" steps="16" priority="middle" source="set1_blue.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set1_lblue_plopping_up.jpg" steps="16" priority="middle" source="set1_lblue.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set1_purple_plopping_up.jpg" steps="16" priority="middle" source="set1_purple.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set1_white_plopping_up.jpg" steps="16" priority="middle" source="set1_white.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set1_joker_plopping_up.jpg" steps="16" priority="middle" source="set1_joker.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set1_black_plopping_up.jpg" steps="16" priority="middle" source="set1_black.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>	
	<transformanimation name="set1_eimer_plopping_up.jpg" steps="16" priority="middle" source="set1_eimer.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>	
	<transformanimation name="set1_twocolorbluewhite_plopping_up.jpg" steps="16" priority="middle" source="set1_twocolorbluewhite.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set1_twocolorgreenyellow_plopping_up.jpg" steps="16" priority="middle" source="set1_twocolorgreenyellow.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set1_twocolorredorange_plopping_up.jpg" steps="16" priority="middle" source="set1_twocolorredorange.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>				
	<transformanimation name="set1_glow.jpg" steps="15" priority="middle" source="bluestar_set1_glowstill.tga" startscale="800" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0" blitmode="additive"/>
	<transformanimation name="set1_3x_plopping_up.jpg" steps="16" priority="middle" source="set1_3x.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>		
	<transformanimation name="set1_6x_plopping_up.jpg" steps="16" priority="middle" source="set1_6x.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>		
	<transformanimation name="set1_9x_plopping_up.jpg" steps="16" priority="middle" source="set1_9x.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>					
	<transformanimation name="set1_dynamite_plopping_up.jpg" steps="16" priority="low" source="set1_dynamite.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>			
	<transformanimation name="set1_hourglass_plopping_up.jpg" steps="16" priority="low" source="set1_hourglass.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>					
	
	<bmpanimation name="set1_explosion.jpg" priority="low" frames="set1_explosion0.jpg,set1_explosion1.jpg,set1_explosion2.jpg,set1_explosion3.jpg,set1_explosion4.jpg,set1_explosion5.jpg,set1_explosion6.jpg,set1_explosion7.jpg,set1_explosion8.jpg,set1_explosion9.jpg,set1_explosion10.jpg,set1_explosion11.jpg,set1_explosion12.jpg,set1_explosion13.jpg"/>
	<transformanimation name="set1_propeller_plopping_up.jpg" steps="16" priority="low" source="set1_propeller0.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>					
   	<bmpanimation name="set1_propeller_active.jpg" priority="low" frames="set1_propeller0.jpg,set1_propeller1.jpg,set1_propeller2.jpg,set1_propeller3.jpg,set1_propeller4.jpg"/>        

	
        <transformanimation name="set1_sfx0part1" priority="low" source="bluestar_set1_glitzern2.tga" startscale="231" startrotation="0" endscale="1000" endrotation="83" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" steps="12" startred="0" startgreen="0" startblue="0" endred="0" endgreen="0" endblue="0" blitmode ="additive"></transformanimation>
        <transformanimation name="set1_sfx0part2" priority="low" source="bluestar_set1_glitzern2.tga" startscale="1000" startrotation="83" endscale="231" endrotation="166" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" steps="12" startred="0" startgreen="0" startblue="0" endred="0" endgreen="0" endblue="0" blitmode ="additive"></transformanimation>            
        <transformanimation name="set1_particleanim" priority="middle" source="bluestar_set1_particle.tga" startscale="1000" startrotation="0" endscale="1000" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="-950" steps="5" startred="0" startgreen="0" startblue="0" endred="0" endgreen="0" endblue="0" blitmode ="additive"></transformanimation>           
	<transformanimation name="cloud_plopping_up.jpg" steps="10" priority="low" source="bluestar_cloud.tga" startscale="400" endscale="200" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>					
</animations>


<fontres name="set1_lcdfont" dibres="bluestar_fonts.tga" alphares="bluestar_set3_A_fonts.tga" priority="high">
<!--IMPORTANT: a space must be represented as _ in the script-->
  <fontchar   coords="0,86,15,106" name="0"></fontchar> 
  <fontchar   coords="15,86,24,106" name="1"></fontchar> 
  <fontchar   coords="24,86,38,106" name="2"></fontchar> 
  <fontchar   coords="38,86,53,106" name="3"></fontchar> 
  <fontchar   coords="52,86,67,106" name="4"></fontchar>   
  <fontchar   coords="67,86,82,106" name="5"></fontchar> 
  <fontchar   coords="81,86,96,106" name="6"></fontchar> 
  <fontchar   coords="95,86,109,106" name="7"></fontchar> 
  <fontchar   coords="108,86,123,106" name="8"></fontchar> 
  <fontchar   coords="122,86,137,106" name="9"></fontchar> 
  <fontchar   coords="137,86,144,106" name=":"></fontchar> 
  <fontchar   coords="145,86,159,106" name="x"></fontchar> 
  <fontchar   coords="398,86,412,106" name=" "></fontchar>  
</fontres>


<aliases>
	<alias source="bluestar_set3_background.tga" altname="set3_background.jpg"/>
	<alias source="set1_lcdfont" altname="set1_combofont"/>	
</aliases>

</fscript>