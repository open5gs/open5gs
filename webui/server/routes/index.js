const express = require('express');
const auth = require('./auth');
const db = require('./db')

const router = express.Router();

const secret = process.env.JWT_SECRET_KEY;

const passport = require('passport');
const JWTstrategy = require('passport-jwt').Strategy;
const ExtractJWT = require('passport-jwt').ExtractJwt;

const Account = require('../models/account');

passport.use(
  new JWTstrategy(
    {
      secretOrKey: secret,
      jwtFromRequest: ExtractJWT.fromAuthHeaderWithScheme('bearer')
    },
    async (token, done) => {
      try {
        if (!token.user || !token.user._id) {
          return done(null, false);
        }

        // A token can outlive an account or a role change. Look up the
        // current account by ID because another account may reuse the name.
        const account = await Account.findById(
          token.user._id, 'username roles').lean();
        if (!account) {
          return done(null, false);
        }

        return done(null, account);
      } catch (error) {
        done(error);
      }
    }
  )
);

router.use('/auth', auth);
router.use('/db', passport.authenticate('jwt', { session: false }), db);

module.exports = router;
